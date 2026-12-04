// Copyright (c) 2022-present The Bitcoin Core developers
// Distributed under the MIT software license, see the accompanying
// file COPYING or http://www.opensource.org/licenses/mit-license.php.

#define OBSCOINKERNEL_BUILD

#include <kernel/obscoinkernel.h>

#include <attributes.h>
#include <chain.h>
#include <coins.h>
#include <consensus/tx_check.h>
#include <consensus/validation.h>
#include <dbwrapper.h>
#include <kernel/caches.h>
#include <kernel/chainparams.h>
#include <kernel/checks.h>
#include <kernel/context.h>
#include <kernel/notifications_interface.h>
#include <kernel/warning.h>
#include <node/blockstorage.h>
#include <node/chainstate.h>
#include <primitives/block.h>
#include <primitives/transaction.h>
#include <script/interpreter.h>
#include <script/script.h>
#include <script/verify_flags.h>
#include <serialize.h>
#include <streams.h>
#include <sync.h>
#include <uint256.h>
#include <undo.h>
#include <util/check.h>
#include <util/fs.h>
#include <util/log.h>
#include <util/result.h>
#include <util/signalinterrupt.h>
#include <util/stdmutex.h>
#include <util/string.h>
#include <util/task_runner.h>
#include <util/time.h>
#include <util/translation.h>
#include <validation.h>
#include <validationinterface.h>

#include <atomic>
#include <cstddef>
#include <cstring>
#include <exception>
#include <iterator>
#include <limits>
#include <list>
#include <memory>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

namespace Consensus {
struct Params;
} // namespace Consensus

using kernel::ChainstateRole;
using util::ImmediateTaskRunner;

// Define G_TRANSLATION_FUN symbol in libobscoinkernel library so users of the
// library aren't required to export this symbol
extern const TranslateFn G_TRANSLATION_FUN{nullptr};

static const kernel::Context obsck_context_static{};

namespace {

bool is_valid_flag_combination(script_verify_flags flags)
{
    if (flags & SCRIPT_VERIFY_CLEANSTACK && ~flags & (SCRIPT_VERIFY_P2SH | SCRIPT_VERIFY_WITNESS)) return false;
    if (flags & SCRIPT_VERIFY_WITNESS && ~flags & SCRIPT_VERIFY_P2SH) return false;
    return true;
}

class WriterStream
{
private:
    obsck_WriteBytes m_writer;
    void* m_user_data;

public:
    WriterStream(obsck_WriteBytes writer, void* user_data)
        : m_writer{writer}, m_user_data{user_data} {}

    //
    // Stream subset
    //
    void write(std::span<const std::byte> src)
    {
        if (m_writer(src.data(), src.size(), m_user_data) != 0) {
            throw std::runtime_error("Failed to write serialization data");
        }
    }

    template <typename T>
    WriterStream& operator<<(const T& obj)
    {
        ::Serialize(*this, obj);
        return *this;
    }
};

template <typename C, typename CPP>
struct Handle {
    static C* ref(CPP* cpp_type)
    {
        return reinterpret_cast<C*>(cpp_type);
    }

    static const C* ref(const CPP* cpp_type)
    {
        return reinterpret_cast<const C*>(cpp_type);
    }

    template <typename... Args>
    static C* create(Args&&... args)
    {
        auto cpp_obj{std::make_unique<CPP>(std::forward<Args>(args)...)};
        return ref(cpp_obj.release());
    }

    static C* copy(const C* ptr)
    {
        auto cpp_obj{std::make_unique<CPP>(get(ptr))};
        return ref(cpp_obj.release());
    }

    static const CPP& get(const C* ptr)
    {
        return *reinterpret_cast<const CPP*>(ptr);
    }

    static CPP& get(C* ptr)
    {
        return *reinterpret_cast<CPP*>(ptr);
    }

    static void operator delete(void* ptr)
    {
        delete reinterpret_cast<CPP*>(ptr);
    }
};

} // namespace

struct obsck_BlockTreeEntry: Handle<obsck_BlockTreeEntry, CBlockIndex> {};
struct obsck_LogEntry : Handle<obsck_LogEntry, util::log::Entry> {};
struct obsck_Block : Handle<obsck_Block, std::shared_ptr<const CBlock>> {};
struct obsck_BlockValidationState : Handle<obsck_BlockValidationState, BlockValidationState> {};
struct obsck_TxValidationState : Handle<obsck_TxValidationState, TxValidationState> {};

namespace {

constexpr util::log::Level to_util(obsck_LogLevel level)
{
    switch (level) {
    case obsck_LogLevel_TRACE: {
        return util::log::Level::Trace;
    }
    case obsck_LogLevel_DEBUG: {
        return util::log::Level::Debug;
    }
    case obsck_LogLevel_INFO: {
        return util::log::Level::Info;
    }
    case obsck_LogLevel_WARNING: {
        return util::log::Level::Warning;
    }
    case obsck_LogLevel_ERROR: {
        return util::log::Level::Error;
    }
    }
    AssertUnreachable();
}

obsck_SynchronizationState cast_state(SynchronizationState state)
{
    switch (state) {
    case SynchronizationState::INIT_REINDEX:
        return obsck_SynchronizationState_INIT_REINDEX;
    case SynchronizationState::INIT_DOWNLOAD:
        return obsck_SynchronizationState_INIT_DOWNLOAD;
    case SynchronizationState::POST_INIT:
        return obsck_SynchronizationState_POST_INIT;
    } // no default case, so the compiler can warn about missing cases
    AssertUnreachable();
}

obsck_Warning cast_obsck_warning(kernel::Warning warning)
{
    switch (warning) {
    case kernel::Warning::UNKNOWN_NEW_RULES_ACTIVATED:
        return obsck_Warning_UNKNOWN_NEW_RULES_ACTIVATED;
    case kernel::Warning::LARGE_WORK_INVALID_CHAIN:
        return obsck_Warning_LARGE_WORK_INVALID_CHAIN;
    } // no default case, so the compiler can warn about missing cases
    AssertUnreachable();
}

constexpr obsck_LogLevel to_obsck(util::log::Level level)
{
    switch (level) {
    case util::log::Level::Trace: {
        return obsck_LogLevel_TRACE;
    }
    case util::log::Level::Debug: {
        return obsck_LogLevel_DEBUG;
    }
    case util::log::Level::Info: {
        return obsck_LogLevel_INFO;
    }
    case util::log::Level::Warning: {
        return obsck_LogLevel_WARNING;
    }
    case util::log::Level::Error: {
        return obsck_LogLevel_ERROR;
    }
    } // no default case, so the compiler can warn about missing cases
    AssertUnreachable();
}

constexpr obsck_StringView to_obsck(std::string_view str)
{
    return {.data = str.data(), .len = str.size()};
}

constexpr obsck_LogCategory to_obsck(BCLog::LogFlags flag)
{
    switch (flag) {
    case BCLog::LogFlags::ALL: {
        return obsck_LogCategory_NONE;
    }
    case BCLog::LogFlags::BENCH: {
        return obsck_LogCategory_BENCH;
    }
    case BCLog::LogFlags::BLOCKSTORAGE: {
        return obsck_LogCategory_BLOCKSTORAGE;
    }
    case BCLog::LogFlags::COINDB: {
        return obsck_LogCategory_COINDB;
    }
    case BCLog::LogFlags::LEVELDB: {
        return obsck_LogCategory_LEVELDB;
    }
#ifdef DEBUG_LOCKCONTENTION
    case BCLog::LogFlags::LOCK: {
        return obsck_LogCategory_LOCK;
    }
#endif
    case BCLog::LogFlags::MEMPOOL: {
        return obsck_LogCategory_MEMPOOL;
    }
    case BCLog::LogFlags::PRUNE: {
        return obsck_LogCategory_PRUNE;
    }
    case BCLog::LogFlags::RAND: {
        return obsck_LogCategory_RAND;
    }
    case BCLog::LogFlags::REINDEX: {
        return obsck_LogCategory_REINDEX;
    }
    case BCLog::LogFlags::TXPACKAGES: {
        return obsck_LogCategory_TXPACKAGES;
    }
    case BCLog::LogFlags::VALIDATION: {
        return obsck_LogCategory_VALIDATION;
    }
    case BCLog::LogFlags::KERNEL: {
        return obsck_LogCategory_KERNEL;
    }
    default: {
        // Every category the kernel library can emit must be mapped above. This cannot be enforced
        // at compile time, so abort in debug builds to catch it early, and deliver the entry as
        // uncategorized otherwise.
        Assume(false);
        return obsck_LogCategory_NONE;
    }
    }
}

class KernelNotifications final : public kernel::Notifications
{
private:
    obsck_NotificationInterfaceCallbacks m_cbs;

public:
    KernelNotifications(obsck_NotificationInterfaceCallbacks cbs)
        : m_cbs{cbs}
    {
    }

    ~KernelNotifications()
    {
        if (m_cbs.user_data && m_cbs.user_data_destroy) {
            m_cbs.user_data_destroy(m_cbs.user_data);
        }
        m_cbs.user_data_destroy = nullptr;
        m_cbs.user_data = nullptr;
    }

    kernel::InterruptResult blockTip(SynchronizationState state, const CBlockIndex& index, double verification_progress) override
    {
        if (m_cbs.block_tip) m_cbs.block_tip(m_cbs.user_data, cast_state(state), obsck_BlockTreeEntry::ref(&index), verification_progress);
        return {};
    }
    void headerTip(SynchronizationState state, int64_t height, int64_t timestamp, bool presync) override
    {
        if (m_cbs.header_tip) m_cbs.header_tip(m_cbs.user_data, cast_state(state), height, timestamp, presync ? 1 : 0);
    }
    void progress(const bilingual_str& title, int progress_percent, bool resume_possible) override
    {
        if (m_cbs.progress) m_cbs.progress(m_cbs.user_data, title.original.c_str(), title.original.length(), progress_percent, resume_possible ? 1 : 0);
    }
    void warningSet(kernel::Warning id, const bilingual_str& message) override
    {
        if (m_cbs.warning_set) m_cbs.warning_set(m_cbs.user_data, cast_obsck_warning(id), message.original.c_str(), message.original.length());
    }
    void warningUnset(kernel::Warning id) override
    {
        if (m_cbs.warning_unset) m_cbs.warning_unset(m_cbs.user_data, cast_obsck_warning(id));
    }
    void flushError(const bilingual_str& message) override
    {
        if (m_cbs.flush_error) m_cbs.flush_error(m_cbs.user_data, message.original.c_str(), message.original.length());
    }
    void fatalError(const bilingual_str& message) override
    {
        if (m_cbs.fatal_error) m_cbs.fatal_error(m_cbs.user_data, message.original.c_str(), message.original.length());
    }
};

class KernelValidationInterface final : public CValidationInterface
{
public:
    obsck_ValidationInterfaceCallbacks m_cbs;

    explicit KernelValidationInterface(const obsck_ValidationInterfaceCallbacks vi_cbs) : m_cbs{vi_cbs} {}

    ~KernelValidationInterface()
    {
        if (m_cbs.user_data && m_cbs.user_data_destroy) {
            m_cbs.user_data_destroy(m_cbs.user_data);
        }
        m_cbs.user_data = nullptr;
        m_cbs.user_data_destroy = nullptr;
    }

protected:
    void BlockChecked(const std::shared_ptr<const CBlock>& block, const BlockValidationState& stateIn) override
    {
        if (m_cbs.block_checked) {
            m_cbs.block_checked(m_cbs.user_data,
                                obsck_Block::copy(obsck_Block::ref(&block)),
                                obsck_BlockValidationState::ref(&stateIn));
        }
    }

    void NewPoWValidBlock(const CBlockIndex* pindex, const std::shared_ptr<const CBlock>& block) override
    {
        if (m_cbs.pow_valid_block) {
            m_cbs.pow_valid_block(m_cbs.user_data,
                                  obsck_Block::copy(obsck_Block::ref(&block)),
                                  obsck_BlockTreeEntry::ref(pindex));
        }
    }

    void BlockConnected(const ChainstateRole& role, const std::shared_ptr<const CBlock>& block, const CBlockIndex* pindex) override
    {
        if (m_cbs.block_connected) {
            m_cbs.block_connected(m_cbs.user_data,
                                  obsck_Block::copy(obsck_Block::ref(&block)),
                                  obsck_BlockTreeEntry::ref(pindex));
        }
    }

    void BlockDisconnected(const std::shared_ptr<const CBlock>& block, const CBlockIndex* pindex) override
    {
        if (m_cbs.block_disconnected) {
            m_cbs.block_disconnected(m_cbs.user_data,
                                     obsck_Block::copy(obsck_Block::ref(&block)),
                                     obsck_BlockTreeEntry::ref(pindex));
        }
    }
};

struct ContextOptions {
    mutable Mutex m_mutex;
    std::unique_ptr<const CChainParams> m_chainparams GUARDED_BY(m_mutex);
    std::shared_ptr<KernelNotifications> m_notifications GUARDED_BY(m_mutex);
    std::shared_ptr<KernelValidationInterface> m_validation_interface GUARDED_BY(m_mutex);
};

class Context
{
public:
    std::unique_ptr<kernel::Context> m_context;

    std::shared_ptr<KernelNotifications> m_notifications;

    std::unique_ptr<util::SignalInterrupt> m_interrupt;

    std::unique_ptr<ValidationSignals> m_signals;

    std::unique_ptr<const CChainParams> m_chainparams;

    std::shared_ptr<KernelValidationInterface> m_validation_interface;

    Context(const ContextOptions* options, bool& sane)
        : m_context{std::make_unique<kernel::Context>()},
          m_interrupt{std::make_unique<util::SignalInterrupt>()}
    {
        if (options) {
            LOCK(options->m_mutex);
            if (options->m_chainparams) {
                m_chainparams = std::make_unique<const CChainParams>(*options->m_chainparams);
            }
            if (options->m_notifications) {
                m_notifications = options->m_notifications;
            }
            if (options->m_validation_interface) {
                m_signals = std::make_unique<ValidationSignals>(std::make_unique<ImmediateTaskRunner>());
                m_validation_interface = options->m_validation_interface;
                m_signals->RegisterSharedValidationInterface(m_validation_interface);
            }
        }

        if (!m_chainparams) {
            m_chainparams = CChainParams::Main();
        }
        if (!m_notifications) {
            m_notifications = std::make_shared<KernelNotifications>(obsck_NotificationInterfaceCallbacks{
                nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr});
        }

        if (!kernel::SanityChecks(*m_context)) {
            sane = false;
        }
    }

    ~Context()
    {
        if (m_signals) {
            m_signals->UnregisterSharedValidationInterface(m_validation_interface);
        }
    }
};

//! Helper struct to wrap the ChainstateManager-related Options
struct ChainstateManagerOptions {
    mutable Mutex m_mutex;
    ChainstateManager::Options m_chainman_options GUARDED_BY(m_mutex);
    node::BlockManager::Options m_blockman_options GUARDED_BY(m_mutex);
    std::shared_ptr<const Context> m_context;
    node::ChainstateLoadOptions m_chainstate_load_options GUARDED_BY(m_mutex);
    uint64_t m_db_cache_bytes GUARDED_BY(m_mutex){DEFAULT_KERNEL_CACHE};

    ChainstateManagerOptions(const std::shared_ptr<const Context>& context, const fs::path& data_dir, const fs::path& blocks_dir)
        : m_chainman_options{ChainstateManager::Options{
              .chainparams = *context->m_chainparams,
              .datadir = data_dir,
              .notifications = *context->m_notifications,
              .signals = context->m_signals.get()}},
          m_blockman_options{node::BlockManager::Options{
              .chainparams = *context->m_chainparams,
              .blocks_dir = blocks_dir,
              .notifications = *context->m_notifications,
              .block_tree_db_params = DBParams{
                  .path = data_dir / "blocks" / "index",
                  .cache_bytes = kernel::CacheSizes{DEFAULT_KERNEL_CACHE}.block_tree_db,
              }}},
          m_context{context}, m_chainstate_load_options{node::ChainstateLoadOptions{}}
    {
    }
};

struct ChainMan {
    std::unique_ptr<ChainstateManager> m_chainman;
    std::shared_ptr<const Context> m_context;

    ChainMan(std::unique_ptr<ChainstateManager> chainman, std::shared_ptr<const Context> context)
        : m_chainman(std::move(chainman)), m_context(std::move(context)) {}
};

struct UserDataDeleter {
    obsck_DestroyCallback destroy;
    void operator()(void* user_data) const
    {
        if (destroy) destroy(user_data);
    }
};
//! Owns a caller-provided user_data pointer and frees it with its destroy callback.
using UserData = std::unique_ptr<void, UserDataDeleter>;

//! Holds state for kernel logging subscribers: the registered callbacks and the minimum level.
//! Shared by all obsck_LoggingConnection instances.
class KernelLogger
{
    //! A registered obsck_LogCallback. Owns user_data.
    struct Callback {
        obsck_LogCallback fn;
        UserData user_data;

        void operator()(const obsck_LogEntry* entry) const { fn(user_data.get(), entry); }
    };

    mutable StdMutex m_mutex;
    //! All registered callbacks that are executed through Log.
    std::list<Callback> m_callbacks GUARDED_BY(m_mutex);
    //! Size of m_callbacks. Can be stale when read without m_mutex.
    std::atomic<size_t> m_callback_count{0};
    //! Entries below this level are not delivered.
    std::atomic<util::log::Level> m_min_level{util::log::Level::Info};

    //! Unregisters and destroys the callback. Waits for an in-flight Log to finish, then destroys
    //! the callback (and its user_data) outside m_mutex.
    void UnregisterCallback(std::list<Callback>::iterator it) EXCLUSIVE_LOCKS_REQUIRED(!m_mutex);

public:
    //! Owns a registered logging callback. Unregisters it on destruction. A moved-from handle
    //! owns nothing and does not unregister.
    class CallbackHandle
    {
        KernelLogger* m_logger;
        std::list<Callback>::iterator m_it;

    public:
        CallbackHandle(KernelLogger& logger LIFETIMEBOUND, std::list<Callback>::iterator it)
            : m_logger{&logger}, m_it{it} {}
        CallbackHandle(CallbackHandle&& other) noexcept
            : m_logger{std::exchange(other.m_logger, nullptr)}, m_it{other.m_it} {}
        CallbackHandle& operator=(CallbackHandle&&) = delete;
        ~CallbackHandle()
        {
            if (m_logger) m_logger->UnregisterCallback(m_it);
        }
    };

    //! Registers a logging callback. Takes ownership of user_data, also when registration fails.
    [[nodiscard]] CallbackHandle RegisterCallback(obsck_LogCallback fn, UserData user_data) EXCLUSIVE_LOCKS_REQUIRED(!m_mutex);
    //! Set the minimum log level.
    void SetMinLevel(obsck_LogLevel level)
    {
        m_min_level.store(to_util(level), std::memory_order_relaxed);
    }

    //! True if level is not below minimum level and at least one callback is registered.
    bool ShouldLog(util::log::Level level) const
    {
        return level >= m_min_level.load(std::memory_order_relaxed) &&
               m_callback_count.load(std::memory_order_relaxed) > 0;
    }
    //! Deliver the entry to every registered callback while holding m_mutex, regardless of its
    //! level. Exceptions from callbacks are swallowed.
    void Log(const util::log::Entry& entry) const EXCLUSIVE_LOCKS_REQUIRED(!m_mutex);
    //! Log() the entry if ShouldLog() passes for its level.
    void MaybeLog(const util::log::Entry& entry) const EXCLUSIVE_LOCKS_REQUIRED(!m_mutex)
    {
        if (ShouldLog(entry.level)) {
            Log(entry);
        }
    }
};

KernelLogger::CallbackHandle KernelLogger::RegisterCallback(obsck_LogCallback fn, UserData user_data)
{
    // Construct before locking so that a failed push_back destroys user_data outside m_mutex.
    Callback cb{fn, std::move(user_data)};
    STDLOCK(m_mutex);
    m_callbacks.push_back(std::move(cb));
    m_callback_count.fetch_add(1, std::memory_order_relaxed);
    return {*this, std::prev(m_callbacks.end())};
}

void KernelLogger::UnregisterCallback(std::list<Callback>::iterator it)
{
    // Avoid running the callback destructor while holding m_mutex.
    std::list<Callback> dying;
    {
        STDLOCK(m_mutex);
        dying.splice(dying.begin(), m_callbacks, it);
        m_callback_count.fetch_sub(1, std::memory_order_relaxed);
    }
}

void KernelLogger::Log(const util::log::Entry& entry) const
{
    STDLOCK(m_mutex);
    for (const auto& callback : m_callbacks) {
        try {
            callback(obsck_LogEntry::ref(&entry));
        } catch (...) {
            // Can't log the error here because we're already inside the logging path (would
            // deadlock on m_mutex).
        }
    }
}

} // namespace

struct obsck_Transaction : Handle<obsck_Transaction, std::shared_ptr<const CTransaction>> {};
struct obsck_TransactionOutput : Handle<obsck_TransactionOutput, CTxOut> {};
struct obsck_ScriptPubkey : Handle<obsck_ScriptPubkey, CScript> {};
struct obsck_LoggingConnection : Handle<obsck_LoggingConnection, KernelLogger::CallbackHandle> {};
struct obsck_ContextOptions : Handle<obsck_ContextOptions, ContextOptions> {};
struct obsck_Context : Handle<obsck_Context, std::shared_ptr<const Context>> {};
struct obsck_ChainParameters : Handle<obsck_ChainParameters, CChainParams> {};
struct obsck_ChainstateManagerOptions : Handle<obsck_ChainstateManagerOptions, ChainstateManagerOptions> {};
struct obsck_ChainstateManager : Handle<obsck_ChainstateManager, ChainMan> {};
struct obsck_Chain : Handle<obsck_Chain, CChain> {};
struct obsck_BlockSpentOutputs : Handle<obsck_BlockSpentOutputs, std::shared_ptr<CBlockUndo>> {};
struct obsck_TransactionSpentOutputs : Handle<obsck_TransactionSpentOutputs, CTxUndo> {};
struct obsck_Coin : Handle<obsck_Coin, Coin> {};
struct obsck_BlockHash : Handle<obsck_BlockHash, uint256> {};
struct obsck_TransactionInput : Handle<obsck_TransactionInput, CTxIn> {};
struct obsck_WitnessStack : Handle<obsck_WitnessStack, CScriptWitness> {};
struct obsck_TransactionOutPoint: Handle<obsck_TransactionOutPoint, COutPoint> {};
struct obsck_Txid: Handle<obsck_Txid, Txid> {};
struct obsck_Wtxid: Handle<obsck_Wtxid, Wtxid> {};
struct obsck_PrecomputedTransactionData : Handle<obsck_PrecomputedTransactionData, PrecomputedTransactionData> {};
struct obsck_BlockHeader: Handle<obsck_BlockHeader, CBlockHeader> {};
struct obsck_ConsensusParams: Handle<obsck_ConsensusParams, Consensus::Params> {};

obsck_Transaction* obsck_transaction_create(const void* raw_transaction, size_t raw_transaction_len)
{
    assert(raw_transaction != nullptr || raw_transaction_len == 0);
    try {
        SpanReader stream{std::span{reinterpret_cast<const std::byte*>(raw_transaction), raw_transaction_len}};
        return obsck_Transaction::create(std::make_shared<const CTransaction>(deserialize, TX_WITH_WITNESS, stream));
    } catch (...) {
        return nullptr;
    }
}

size_t obsck_transaction_count_outputs(const obsck_Transaction* transaction)
{
    return obsck_Transaction::get(transaction)->vout.size();
}

const obsck_TransactionOutput* obsck_transaction_get_output_at(const obsck_Transaction* transaction, size_t output_index)
{
    const CTransaction& tx = *obsck_Transaction::get(transaction);
    assert(output_index < tx.vout.size());
    return obsck_TransactionOutput::ref(&tx.vout[output_index]);
}

size_t obsck_transaction_count_inputs(const obsck_Transaction* transaction)
{
    return obsck_Transaction::get(transaction)->vin.size();
}

const obsck_TransactionInput* obsck_transaction_get_input_at(const obsck_Transaction* transaction, size_t input_index)
{
    assert(input_index < obsck_Transaction::get(transaction)->vin.size());
    return obsck_TransactionInput::ref(&obsck_Transaction::get(transaction)->vin[input_index]);
}

uint32_t obsck_transaction_get_version(const obsck_Transaction* transaction)
{
    return obsck_Transaction::get(transaction)->version;
}

uint32_t obsck_transaction_get_locktime(const obsck_Transaction* transaction)
{
    return obsck_Transaction::get(transaction)->nLockTime;
}

const obsck_Txid* obsck_transaction_get_txid(const obsck_Transaction* transaction)
{
    return obsck_Txid::ref(&obsck_Transaction::get(transaction)->GetHash());
}

int obsck_transaction_has_witness(const obsck_Transaction* transaction)
{
    return obsck_Transaction::get(transaction)->HasWitness() ? 1 : 0;
}

const obsck_Wtxid* obsck_transaction_get_wtxid(const obsck_Transaction* transaction)
{
    return obsck_Wtxid::ref(&obsck_Transaction::get(transaction)->GetWitnessHash());
}

obsck_Transaction* obsck_transaction_copy(const obsck_Transaction* transaction)
{
    return obsck_Transaction::copy(transaction);
}

int obsck_transaction_to_bytes(const obsck_Transaction* transaction, obsck_WriteBytes writer, void* user_data)
{
    try {
        WriterStream ws{writer, user_data};
        ws << TX_WITH_WITNESS(obsck_Transaction::get(transaction));
        return 0;
    } catch (...) {
        return -1;
    }
}

void obsck_transaction_destroy(obsck_Transaction* transaction)
{
    delete transaction;
}

obsck_ScriptPubkey* obsck_script_pubkey_create(const void* script_pubkey, size_t script_pubkey_len)
{
    assert(script_pubkey != nullptr || script_pubkey_len == 0);
    auto data = std::span{reinterpret_cast<const uint8_t*>(script_pubkey), script_pubkey_len};
    return obsck_ScriptPubkey::create(data.begin(), data.end());
}

int obsck_script_pubkey_to_bytes(const obsck_ScriptPubkey* script_pubkey_, obsck_WriteBytes writer, void* user_data)
{
    const auto& script_pubkey{obsck_ScriptPubkey::get(script_pubkey_)};
    return writer(script_pubkey.data(), script_pubkey.size(), user_data);
}

obsck_ScriptPubkey* obsck_script_pubkey_copy(const obsck_ScriptPubkey* script_pubkey)
{
    return obsck_ScriptPubkey::copy(script_pubkey);
}

void obsck_script_pubkey_destroy(obsck_ScriptPubkey* script_pubkey)
{
    delete script_pubkey;
}

obsck_TransactionOutput* obsck_transaction_output_create(const obsck_ScriptPubkey* script_pubkey, int64_t amount)
{
    return obsck_TransactionOutput::create(amount, obsck_ScriptPubkey::get(script_pubkey));
}

obsck_TransactionOutput* obsck_transaction_output_copy(const obsck_TransactionOutput* output)
{
    return obsck_TransactionOutput::copy(output);
}

const obsck_ScriptPubkey* obsck_transaction_output_get_script_pubkey(const obsck_TransactionOutput* output)
{
    return obsck_ScriptPubkey::ref(&obsck_TransactionOutput::get(output).scriptPubKey);
}

int64_t obsck_transaction_output_get_amount(const obsck_TransactionOutput* output)
{
    return obsck_TransactionOutput::get(output).nValue;
}

void obsck_transaction_output_destroy(obsck_TransactionOutput* output)
{
    delete output;
}

obsck_PrecomputedTransactionData* obsck_precomputed_transaction_data_create(
    const obsck_Transaction* tx_to,
    const obsck_TransactionOutput** spent_outputs_, size_t spent_outputs_len)
{
    try {
        const CTransaction& tx{*obsck_Transaction::get(tx_to)};
        auto txdata{obsck_PrecomputedTransactionData::create()};
        if (spent_outputs_ != nullptr && spent_outputs_len > 0) {
            assert(spent_outputs_len == tx.vin.size());
            std::vector<CTxOut> spent_outputs;
            spent_outputs.reserve(spent_outputs_len);
            for (size_t i = 0; i < spent_outputs_len; i++) {
                const CTxOut& tx_out{obsck_TransactionOutput::get(spent_outputs_[i])};
                spent_outputs.push_back(tx_out);
            }
            obsck_PrecomputedTransactionData::get(txdata).Init(tx, std::move(spent_outputs));
        } else {
            obsck_PrecomputedTransactionData::get(txdata).Init(tx, {});
        }

        return txdata;
    } catch (...) {
        return nullptr;
    }
}

obsck_PrecomputedTransactionData* obsck_precomputed_transaction_data_copy(const obsck_PrecomputedTransactionData* precomputed_txdata)
{
    return obsck_PrecomputedTransactionData::copy(precomputed_txdata);
}

void obsck_precomputed_transaction_data_destroy(obsck_PrecomputedTransactionData* precomputed_txdata)
{
    delete precomputed_txdata;
}

int obsck_script_pubkey_verify(const obsck_ScriptPubkey* script_pubkey,
                              const int64_t amount,
                              const obsck_Transaction* tx_to,
                              const obsck_PrecomputedTransactionData* precomputed_txdata,
                              const unsigned int input_index,
                              const obsck_ScriptVerificationFlags flags,
                              obsck_ScriptVerifyStatus* status)
{
    // Assert that all specified flags are part of the interface before continuing
    assert((flags & ~obsck_ScriptVerificationFlags_ALL) == 0);

    if (!is_valid_flag_combination(script_verify_flags::from_int(flags))) {
        if (status) *status = obsck_ScriptVerifyStatus_ERROR_INVALID_FLAGS_COMBINATION;
        return 0;
    }

    const CTransaction& tx{*obsck_Transaction::get(tx_to)};
    assert(input_index < tx.vin.size());

    const PrecomputedTransactionData& txdata{precomputed_txdata ? obsck_PrecomputedTransactionData::get(precomputed_txdata) : PrecomputedTransactionData(tx)};

    if (flags & obsck_ScriptVerificationFlags_TAPROOT && txdata.m_spent_outputs.empty()) {
        if (status) *status = obsck_ScriptVerifyStatus_ERROR_SPENT_OUTPUTS_REQUIRED;
        return 0;
    }

    if (status) *status = obsck_ScriptVerifyStatus_OK;

    bool result = VerifyScript(tx.vin[input_index].scriptSig,
                               obsck_ScriptPubkey::get(script_pubkey),
                               &tx.vin[input_index].scriptWitness,
                               script_verify_flags::from_int(flags),
                               TransactionSignatureChecker(&tx, input_index, amount, txdata, MissingDataBehavior::FAIL),
                               nullptr);
    return result ? 1 : 0;
}

obsck_TransactionInput* obsck_transaction_input_copy(const obsck_TransactionInput* input)
{
    return obsck_TransactionInput::copy(input);
}

const obsck_TransactionOutPoint* obsck_transaction_input_get_out_point(const obsck_TransactionInput* input)
{
    return obsck_TransactionOutPoint::ref(&obsck_TransactionInput::get(input).prevout);
}

uint32_t obsck_transaction_input_get_sequence(const obsck_TransactionInput* input)
{
    return obsck_TransactionInput::get(input).nSequence;
}

const obsck_WitnessStack* obsck_transaction_input_get_witness_stack(const obsck_TransactionInput* input)
{
    return obsck_WitnessStack::ref(&obsck_TransactionInput::get(input).scriptWitness);
}

int obsck_transaction_input_get_script_sig(const obsck_TransactionInput* input, obsck_WriteBytes writer, void* user_data)
{
    const auto& script_sig{obsck_TransactionInput::get(input).scriptSig};
    return writer(script_sig.data(), script_sig.size(), user_data);
}

void obsck_transaction_input_destroy(obsck_TransactionInput* input)
{
    delete input;
}

size_t obsck_witness_stack_count_items(const obsck_WitnessStack* witness_stack)
{
    return obsck_WitnessStack::get(witness_stack).size();
}

int obsck_witness_stack_get_item_at(const obsck_WitnessStack* witness_stack, size_t index, obsck_WriteBytes writer, void* user_data)
{
    const auto& stack{obsck_WitnessStack::get(witness_stack)};
    assert(index < stack.size());
    // Look up the element once.
    const auto element = stack[index];
    return writer(element.data(), element.size(), user_data);
}

obsck_WitnessStack* obsck_witness_stack_copy(const obsck_WitnessStack* witness_stack)
{
    return obsck_WitnessStack::copy(witness_stack);
}

void obsck_witness_stack_destroy(obsck_WitnessStack* witness_stack)
{
    delete witness_stack;
}

obsck_TransactionOutPoint* obsck_transaction_out_point_copy(const obsck_TransactionOutPoint* out_point)
{
    return obsck_TransactionOutPoint::copy(out_point);
}

uint32_t obsck_transaction_out_point_get_index(const obsck_TransactionOutPoint* out_point)
{
    return obsck_TransactionOutPoint::get(out_point).n;
}

const obsck_Txid* obsck_transaction_out_point_get_txid(const obsck_TransactionOutPoint* out_point)
{
    return obsck_Txid::ref(&obsck_TransactionOutPoint::get(out_point).hash);
}

void obsck_transaction_out_point_destroy(obsck_TransactionOutPoint* out_point)
{
    delete out_point;
}

obsck_Txid* obsck_txid_copy(const obsck_Txid* txid)
{
    return obsck_Txid::copy(txid);
}

void obsck_txid_to_bytes(const obsck_Txid* txid, unsigned char output[32])
{
    std::memcpy(output, obsck_Txid::get(txid).begin(), 32);
}

int obsck_txid_equals(const obsck_Txid* txid1, const obsck_Txid* txid2)
{
    return obsck_Txid::get(txid1) == obsck_Txid::get(txid2);
}

void obsck_txid_destroy(obsck_Txid* txid)
{
    delete txid;
}

obsck_Wtxid* obsck_wtxid_copy(const obsck_Wtxid* wtxid)
{
    return obsck_Wtxid::copy(wtxid);
}

void obsck_wtxid_to_bytes(const obsck_Wtxid* wtxid, unsigned char output[32])
{
    std::memcpy(output, obsck_Wtxid::get(wtxid).begin(), 32);
}

int obsck_wtxid_equals(const obsck_Wtxid* wtxid1, const obsck_Wtxid* wtxid2)
{
    return obsck_Wtxid::get(wtxid1) == obsck_Wtxid::get(wtxid2);
}

void obsck_wtxid_destroy(obsck_Wtxid* wtxid)
{
    delete wtxid;
}

namespace {
//! The process-wide kernel logger. Intentionally leaked to avoid static destruction order issues,
//! matching the node's LogInstance().
KernelLogger& GetKernelLogger()
{
    static KernelLogger* logger{new KernelLogger};
    return *logger;
}
} // namespace

namespace util::log {
// Kernel filters on level only. The category is delivered as part of the entry, so consumers can
// filter on it in their callback.
bool ShouldDebugLog(Category /*category*/)
{
    return GetKernelLogger().ShouldLog(Level::Debug);
}

bool ShouldTraceLog(Category /*category*/)
{
    return GetKernelLogger().ShouldLog(Level::Trace);
}

void Log(Entry entry)
{
    // Conditional logging, because the util::log framework doesn't allow us to check if the
    // minimum level exceeds Info.
    GetKernelLogger().MaybeLog(entry);
}
} // namespace util::log


void obsck_logging_set_min_level(obsck_LogLevel level)
{
    GetKernelLogger().SetMinLevel(level);
}

obsck_LoggingConnection* obsck_logging_connection_create(obsck_LogCallback callback, void* user_data, obsck_DestroyCallback user_data_destroy_callback)
{
    assert(callback);
    try {
        // Take ownership before anything can throw, so that user_data is always freed on error.
        UserData data{user_data, {user_data_destroy_callback}};
        auto handle{GetKernelLogger().RegisterCallback(callback, std::move(data))};
        LogDebug(BCLog::KERNEL, "Logger connected.");
        return obsck_LoggingConnection::create(std::move(handle));
    } catch (...) {
        return nullptr;
    }
}

void obsck_logging_connection_destroy(obsck_LoggingConnection* connection)
{
    if (!connection) return;
    LogDebug(BCLog::KERNEL, "Logger disconnecting.");
    delete connection;
}

obsck_StringView obsck_log_entry_get_message(const obsck_LogEntry* entry)
{
    // Some log statements are manually suffixed with a newline.
    return to_obsck(util::RemoveSuffixView(obsck_LogEntry::get(entry).message, "\n"));
}

obsck_StringView obsck_log_entry_get_thread_name(const obsck_LogEntry* entry)
{
    return to_obsck(obsck_LogEntry::get(entry).thread_name);
}

int64_t obsck_log_entry_get_timestamp_ns(const obsck_LogEntry* entry)
{
    return TicksSinceEpoch<std::chrono::nanoseconds>(obsck_LogEntry::get(entry).timestamp);
}

int64_t obsck_log_entry_get_mocktime_s(const obsck_LogEntry* entry)
{
    return obsck_LogEntry::get(entry).mocktime.count();
}

obsck_StringView obsck_log_entry_get_file_name(const obsck_LogEntry* entry)
{
    return to_obsck(obsck_LogEntry::get(entry).source_loc.file_name());
}

obsck_StringView obsck_log_entry_get_function_name(const obsck_LogEntry* entry)
{
    return to_obsck(obsck_LogEntry::get(entry).source_loc.function_name_short());
}

uint32_t obsck_log_entry_get_line(const obsck_LogEntry* entry)
{
    return obsck_LogEntry::get(entry).source_loc.line();
}

obsck_LogLevel obsck_log_entry_get_level(const obsck_LogEntry* entry)
{
    return to_obsck(obsck_LogEntry::get(entry).level);
}

obsck_LogCategory obsck_log_entry_get_category(const obsck_LogEntry* entry)
{
    return to_obsck(static_cast<BCLog::LogFlags>(obsck_LogEntry::get(entry).category));
}

obsck_ChainParameters* obsck_chain_parameters_create(const obsck_ChainType chain_type)
{
    switch (chain_type) {
    case obsck_ChainType_MAINNET: {
        return obsck_ChainParameters::ref(const_cast<CChainParams*>(CChainParams::Main().release()));
    }
    case obsck_ChainType_TESTNET: {
        return obsck_ChainParameters::ref(const_cast<CChainParams*>(CChainParams::TestNet().release()));
    }
    case obsck_ChainType_TESTNET_4: {
        return obsck_ChainParameters::ref(const_cast<CChainParams*>(CChainParams::TestNet4().release()));
    }
    case obsck_ChainType_SIGNET: {
        return obsck_ChainParameters::ref(const_cast<CChainParams*>(CChainParams::SigNet().release()));
    }
    case obsck_ChainType_REGTEST: {
        return obsck_ChainParameters::ref(const_cast<CChainParams*>(CChainParams::RegTest().release()));
    }
    }
    AssertUnreachable();
}

obsck_ChainParameters* obsck_chain_parameters_create_signet(const void* challenge, size_t challenge_len)
{
    assert(challenge != nullptr || challenge_len == 0);
    const uint8_t* p = static_cast<const uint8_t*>(challenge);
    CChainParams::SigNetOptions options{
        .challenge = std::vector<uint8_t>{p, p + challenge_len},
    };
    return obsck_ChainParameters::ref(const_cast<CChainParams*>(CChainParams::SigNet(options).release()));
}

obsck_ChainParameters* obsck_chain_parameters_copy(const obsck_ChainParameters* chain_parameters)
{
    return obsck_ChainParameters::copy(chain_parameters);
}

const obsck_ConsensusParams* obsck_chain_parameters_get_consensus_params(const obsck_ChainParameters* chain_parameters)
{
    return obsck_ConsensusParams::ref(&obsck_ChainParameters::get(chain_parameters).GetConsensus());
}

void obsck_chain_parameters_destroy(obsck_ChainParameters* chain_parameters)
{
    delete chain_parameters;
}

obsck_ContextOptions* obsck_context_options_create()
{
    return obsck_ContextOptions::create();
}

void obsck_context_options_set_chainparams(obsck_ContextOptions* options, const obsck_ChainParameters* chain_parameters)
{
    // Copy the chainparams, so the caller can free it again
    LOCK(obsck_ContextOptions::get(options).m_mutex);
    obsck_ContextOptions::get(options).m_chainparams = std::make_unique<const CChainParams>(obsck_ChainParameters::get(chain_parameters));
}

void obsck_context_options_set_notifications(obsck_ContextOptions* options, obsck_NotificationInterfaceCallbacks notifications)
{
    // The KernelNotifications are copy-initialized, so the caller can free them again.
    LOCK(obsck_ContextOptions::get(options).m_mutex);
    obsck_ContextOptions::get(options).m_notifications = std::make_shared<KernelNotifications>(notifications);
}

void obsck_context_options_set_validation_interface(obsck_ContextOptions* options, obsck_ValidationInterfaceCallbacks vi_cbs)
{
    LOCK(obsck_ContextOptions::get(options).m_mutex);
    obsck_ContextOptions::get(options).m_validation_interface = std::make_shared<KernelValidationInterface>(vi_cbs);
}

void obsck_context_options_destroy(obsck_ContextOptions* options)
{
    delete options;
}

obsck_Context* obsck_context_create(const obsck_ContextOptions* options)
{
    bool sane{true};
    const ContextOptions* opts = options ? &obsck_ContextOptions::get(options) : nullptr;
    auto context{std::make_shared<const Context>(opts, sane)};
    if (!sane) {
        LogError("Kernel context sanity check failed.");
        return nullptr;
    }
    return obsck_Context::create(context);
}

obsck_Context* obsck_context_copy(const obsck_Context* context)
{
    return obsck_Context::copy(context);
}

int obsck_context_interrupt(obsck_Context* context)
{
    return (*obsck_Context::get(context)->m_interrupt)() ? 0 : -1;
}

void obsck_context_destroy(obsck_Context* context)
{
    delete context;
}

const obsck_BlockTreeEntry* obsck_block_tree_entry_get_previous(const obsck_BlockTreeEntry* entry)
{
    if (!obsck_BlockTreeEntry::get(entry).pprev) {
        LogInfo("Genesis block has no previous.");
        return nullptr;
    }

    return obsck_BlockTreeEntry::ref(obsck_BlockTreeEntry::get(entry).pprev);
}

const obsck_BlockTreeEntry* obsck_block_tree_entry_get_ancestor(const obsck_BlockTreeEntry* block_tree_entry, int32_t height)
{
    const auto* ancestor{obsck_BlockTreeEntry::get(block_tree_entry).GetAncestor(height)};
    assert(ancestor);
    return obsck_BlockTreeEntry::ref(ancestor);
}

obsck_BlockValidationState* obsck_block_validation_state_create()
{
    return obsck_BlockValidationState::create();
}

obsck_BlockValidationState* obsck_block_validation_state_copy(const obsck_BlockValidationState* state)
{
    return obsck_BlockValidationState::copy(state);
}

void obsck_block_validation_state_destroy(obsck_BlockValidationState* state)
{
    delete state;
}

obsck_ValidationMode obsck_block_validation_state_get_validation_mode(const obsck_BlockValidationState* block_validation_state_)
{
    auto& block_validation_state = obsck_BlockValidationState::get(block_validation_state_);
    if (block_validation_state.IsValid()) return obsck_ValidationMode_VALID;
    if (block_validation_state.IsInvalid()) return obsck_ValidationMode_INVALID;
    return obsck_ValidationMode_INTERNAL_ERROR;
}

obsck_BlockValidationResult obsck_block_validation_state_get_block_validation_result(const obsck_BlockValidationState* block_validation_state_)
{
    auto& block_validation_state = obsck_BlockValidationState::get(block_validation_state_);
    switch (block_validation_state.GetResult()) {
    case BlockValidationResult::BLOCK_RESULT_UNSET:
        return obsck_BlockValidationResult_UNSET;
    case BlockValidationResult::BLOCK_CONSENSUS:
        return obsck_BlockValidationResult_CONSENSUS;
    case BlockValidationResult::BLOCK_CACHED_INVALID:
        return obsck_BlockValidationResult_CACHED_INVALID;
    case BlockValidationResult::BLOCK_INVALID_HEADER:
        return obsck_BlockValidationResult_INVALID_HEADER;
    case BlockValidationResult::BLOCK_MUTATED:
        return obsck_BlockValidationResult_MUTATED;
    case BlockValidationResult::BLOCK_MISSING_PREV:
        return obsck_BlockValidationResult_MISSING_PREV;
    case BlockValidationResult::BLOCK_INVALID_PREV:
        return obsck_BlockValidationResult_INVALID_PREV;
    case BlockValidationResult::BLOCK_TIME_FUTURE:
        return obsck_BlockValidationResult_TIME_FUTURE;
    case BlockValidationResult::BLOCK_HEADER_LOW_WORK:
        return obsck_BlockValidationResult_HEADER_LOW_WORK;
    } // no default case, so the compiler can warn about missing cases
    AssertUnreachable();
}

obsck_ChainstateManagerOptions* obsck_chainstate_manager_options_create(const obsck_Context* context, const char* data_dir, size_t data_dir_len, const char* blocks_dir, size_t blocks_dir_len)
{
    assert(data_dir != nullptr || data_dir_len == 0);
    assert(blocks_dir != nullptr || blocks_dir_len == 0);
    if (data_dir_len == 0 || blocks_dir_len == 0) {
        LogError("Failed to create chainstate manager options: dir must be non-null and non-empty");
        return nullptr;
    }
    try {
        fs::path abs_data_dir{fs::absolute(fs::PathFromString({data_dir, data_dir_len}))};
        fs::create_directories(abs_data_dir);
        fs::path abs_blocks_dir{fs::absolute(fs::PathFromString({blocks_dir, blocks_dir_len}))};
        fs::create_directories(abs_blocks_dir);
        return obsck_ChainstateManagerOptions::create(obsck_Context::get(context), abs_data_dir, abs_blocks_dir);
    } catch (const std::exception& e) {
        LogError("Failed to create chainstate manager options: %s", e.what());
        return nullptr;
    }
}

void obsck_chainstate_manager_options_set_worker_threads_num(obsck_ChainstateManagerOptions* opts, int worker_threads)
{
    LOCK(obsck_ChainstateManagerOptions::get(opts).m_mutex);
    obsck_ChainstateManagerOptions::get(opts).m_chainman_options.worker_threads_num = worker_threads;
}

int obsck_chainstate_manager_options_set_database_cache_bytes(obsck_ChainstateManagerOptions* chainman_opts, uint64_t database_cache_bytes)
{
    if (database_cache_bytes < MIN_DBCACHE_BYTES || database_cache_bytes > MAX_DBCACHE_BYTES) {
        LogError("Failed to set database cache: size is outside the supported range.");
        return -1;
    }

    auto& opts{obsck_ChainstateManagerOptions::get(chainman_opts)};
    LOCK(opts.m_mutex);
    opts.m_db_cache_bytes = database_cache_bytes;
    opts.m_blockman_options.block_tree_db_params.cache_bytes = kernel::CacheSizes{database_cache_bytes}.block_tree_db;
    return 0;
}

void obsck_chainstate_manager_options_destroy(obsck_ChainstateManagerOptions* options)
{
    delete options;
}

int obsck_chainstate_manager_options_set_wipe_dbs(obsck_ChainstateManagerOptions* chainman_opts, int wipe_block_tree_db, int wipe_chainstate_db)
{
    if (wipe_block_tree_db == 1 && wipe_chainstate_db != 1) {
        LogError("Wiping the block tree db without also wiping the chainstate db is currently unsupported.");
        return -1;
    }
    auto& opts{obsck_ChainstateManagerOptions::get(chainman_opts)};
    LOCK(opts.m_mutex);
    opts.m_blockman_options.block_tree_db_params.wipe_data = wipe_block_tree_db == 1;
    opts.m_chainstate_load_options.wipe_chainstate_db = wipe_chainstate_db == 1;
    return 0;
}

void obsck_chainstate_manager_options_update_block_tree_db_in_memory(
    obsck_ChainstateManagerOptions* chainman_opts,
    int block_tree_db_in_memory)
{
    auto& opts{obsck_ChainstateManagerOptions::get(chainman_opts)};
    LOCK(opts.m_mutex);
    opts.m_blockman_options.block_tree_db_params.memory_only = block_tree_db_in_memory == 1;
}

void obsck_chainstate_manager_options_update_chainstate_db_in_memory(
    obsck_ChainstateManagerOptions* chainman_opts,
    int chainstate_db_in_memory)
{
    auto& opts{obsck_ChainstateManagerOptions::get(chainman_opts)};
    LOCK(opts.m_mutex);
    opts.m_chainstate_load_options.coins_db_in_memory = chainstate_db_in_memory == 1;
}

obsck_ChainstateManager* obsck_chainstate_manager_create(
    const obsck_ChainstateManagerOptions* chainman_opts)
{
    auto& opts{obsck_ChainstateManagerOptions::get(chainman_opts)};
    std::unique_ptr<ChainstateManager> chainman;
    try {
        LOCK(opts.m_mutex);
        chainman = std::make_unique<ChainstateManager>(*opts.m_context->m_interrupt, opts.m_chainman_options, opts.m_blockman_options);
    } catch (const std::exception& e) {
        LogError("Failed to create chainstate manager: %s", e.what());
        return nullptr;
    }

    try {
        const auto chainstate_load_opts{WITH_LOCK(opts.m_mutex, return opts.m_chainstate_load_options)};

        const kernel::CacheSizes cache_sizes{WITH_LOCK(opts.m_mutex, return opts.m_db_cache_bytes)};
        auto [status, chainstate_err]{node::LoadChainstate(*chainman, cache_sizes, chainstate_load_opts)};
        if (status != node::ChainstateLoadStatus::SUCCESS) {
            LogError("Failed to load chain state from your data directory: %s", chainstate_err.original);
            return nullptr;
        }
        std::tie(status, chainstate_err) = node::VerifyLoadedChainstate(*chainman, chainstate_load_opts);
        if (status != node::ChainstateLoadStatus::SUCCESS) {
            LogError("Failed to verify loaded chain state from your datadir: %s", chainstate_err.original);
            return nullptr;
        }
        if (auto result = chainman->ActivateBestChains(); !result) {
            LogError("%s", util::ErrorString(result).original);
            return nullptr;
        }
    } catch (const std::exception& e) {
        LogError("Failed to load chainstate: %s", e.what());
        return nullptr;
    }

    return obsck_ChainstateManager::create(std::move(chainman), opts.m_context);
}

const obsck_BlockTreeEntry* obsck_chainstate_manager_get_block_tree_entry_by_hash(const obsck_ChainstateManager* chainman, const obsck_BlockHash* block_hash)
{
    auto block_index = WITH_LOCK(obsck_ChainstateManager::get(chainman).m_chainman->GetMutex(),
                                 return obsck_ChainstateManager::get(chainman).m_chainman->m_blockman.LookupBlockIndex(obsck_BlockHash::get(block_hash)));
    if (!block_index) {
        LogDebug(BCLog::KERNEL, "A block with the given hash is not indexed.");
        return nullptr;
    }
    return obsck_BlockTreeEntry::ref(block_index);
}

const obsck_BlockTreeEntry* obsck_chainstate_manager_get_best_entry(const obsck_ChainstateManager* chainstate_manager)
{
    auto& chainman = *obsck_ChainstateManager::get(chainstate_manager).m_chainman;
    return obsck_BlockTreeEntry::ref(WITH_LOCK(chainman.GetMutex(), return chainman.m_best_header));
}

void obsck_chainstate_manager_destroy(obsck_ChainstateManager* chainman)
{
    {
        LOCK(obsck_ChainstateManager::get(chainman).m_chainman->GetMutex());
        for (const auto& chainstate : obsck_ChainstateManager::get(chainman).m_chainman->m_chainstates) {
            if (chainstate->CanFlushToDisk()) {
                chainstate->ForceFlushStateToDisk();
                chainstate->ResetCoinsViews();
            }
        }
    }

    delete chainman;
}

int obsck_chainstate_manager_import_blocks(obsck_ChainstateManager* chainman, const char** block_file_paths_data, size_t* block_file_paths_lens, size_t block_file_paths_data_len)
{
    try {
        std::vector<fs::path> import_files;
        import_files.reserve(block_file_paths_data_len);
        for (uint32_t i = 0; i < block_file_paths_data_len; i++) {
            if (block_file_paths_data[i] != nullptr) {
                import_files.emplace_back(std::string{block_file_paths_data[i], block_file_paths_lens[i]}.c_str());
            }
        }
        auto& chainman_ref{*obsck_ChainstateManager::get(chainman).m_chainman};
        node::ImportBlocks(chainman_ref, import_files);
        WITH_LOCK(::cs_main, chainman_ref.UpdateIBDStatus());
    } catch (const std::exception& e) {
        LogError("Failed to import blocks: %s", e.what());
        return -1;
    }
    return 0;
}

obsck_Block* obsck_block_create(const void* raw_block, size_t raw_block_length)
{
    assert(raw_block != nullptr || raw_block_length == 0);
    auto block{std::make_shared<CBlock>()};

    SpanReader stream{std::span{reinterpret_cast<const std::byte*>(raw_block), raw_block_length}};

    try {
        stream >> TX_WITH_WITNESS(*block);
    } catch (...) {
        LogDebug(BCLog::KERNEL, "Block decode failed.");
        return nullptr;
    }

    return obsck_Block::create(block);
}

obsck_Block* obsck_block_copy(const obsck_Block* block)
{
    return obsck_Block::copy(block);
}

int obsck_block_check(const obsck_Block* block, const obsck_ConsensusParams* consensus_params, obsck_BlockCheckFlags flags, obsck_BlockValidationState* validation_state)
{
    auto& state = obsck_BlockValidationState::get(validation_state);
    state = BlockValidationState{};

    const bool check_pow    = (flags & obsck_BlockCheckFlags_POW) != 0;
    const bool check_merkle = (flags & obsck_BlockCheckFlags_MERKLE) != 0;

    const bool result = CheckBlock(*obsck_Block::get(block), state, obsck_ConsensusParams::get(consensus_params), /*fCheckPOW=*/check_pow, /*fCheckMerkleRoot=*/check_merkle);

    return result ? 1 : 0;
}

size_t obsck_block_count_transactions(const obsck_Block* block)
{
    return obsck_Block::get(block)->vtx.size();
}

const obsck_Transaction* obsck_block_get_transaction_at(const obsck_Block* block, size_t index)
{
    assert(index < obsck_Block::get(block)->vtx.size());
    return obsck_Transaction::ref(&obsck_Block::get(block)->vtx[index]);
}

obsck_BlockHeader* obsck_block_get_header(const obsck_Block* block)
{
    const auto& block_ptr = obsck_Block::get(block);
    return obsck_BlockHeader::create(static_cast<const CBlockHeader&>(*block_ptr));
}

int obsck_block_to_bytes(const obsck_Block* block, obsck_WriteBytes writer, void* user_data)
{
    try {
        WriterStream ws{writer, user_data};
        ws << TX_WITH_WITNESS(*obsck_Block::get(block));
        return 0;
    } catch (...) {
        return -1;
    }
}

obsck_BlockHash* obsck_block_get_hash(const obsck_Block* block)
{
    return obsck_BlockHash::create(obsck_Block::get(block)->GetHash());
}

void obsck_block_destroy(obsck_Block* block)
{
    delete block;
}

obsck_Block* obsck_block_read(const obsck_ChainstateManager* chainman, const obsck_BlockTreeEntry* entry)
{
    auto block{std::make_shared<CBlock>()};
    if (!obsck_ChainstateManager::get(chainman).m_chainman->m_blockman.ReadBlock(*block, obsck_BlockTreeEntry::get(entry))) {
        LogError("Failed to read block.");
        return nullptr;
    }
    return obsck_Block::create(block);
}

obsck_BlockHeader* obsck_block_tree_entry_get_block_header(const obsck_BlockTreeEntry* entry)
{
    return obsck_BlockHeader::create(obsck_BlockTreeEntry::get(entry).GetBlockHeader());
}

int32_t obsck_block_tree_entry_get_height(const obsck_BlockTreeEntry* entry)
{
    return obsck_BlockTreeEntry::get(entry).nHeight;
}

const obsck_BlockHash* obsck_block_tree_entry_get_block_hash(const obsck_BlockTreeEntry* entry)
{
    return obsck_BlockHash::ref(obsck_BlockTreeEntry::get(entry).phashBlock);
}

int obsck_block_tree_entry_equals(const obsck_BlockTreeEntry* entry1, const obsck_BlockTreeEntry* entry2)
{
    return &obsck_BlockTreeEntry::get(entry1) == &obsck_BlockTreeEntry::get(entry2);
}

obsck_BlockHash* obsck_block_hash_create(const unsigned char block_hash[32])
{
    return obsck_BlockHash::create(std::span<const unsigned char>{block_hash, 32});
}

obsck_BlockHash* obsck_block_hash_copy(const obsck_BlockHash* block_hash)
{
    return obsck_BlockHash::copy(block_hash);
}

void obsck_block_hash_to_bytes(const obsck_BlockHash* block_hash, unsigned char output[32])
{
    std::memcpy(output, obsck_BlockHash::get(block_hash).begin(), 32);
}

int obsck_block_hash_equals(const obsck_BlockHash* hash1, const obsck_BlockHash* hash2)
{
    return obsck_BlockHash::get(hash1) == obsck_BlockHash::get(hash2);
}

void obsck_block_hash_destroy(obsck_BlockHash* hash)
{
    delete hash;
}

obsck_BlockSpentOutputs* obsck_block_spent_outputs_read(const obsck_ChainstateManager* chainman, const obsck_BlockTreeEntry* entry)
{
    auto block_undo{std::make_shared<CBlockUndo>()};
    if (obsck_BlockTreeEntry::get(entry).nHeight < 1) {
        LogDebug(BCLog::KERNEL, "The genesis block does not have any spent outputs.");
        return obsck_BlockSpentOutputs::create(block_undo);
    }
    if (!obsck_ChainstateManager::get(chainman).m_chainman->m_blockman.ReadBlockUndo(*block_undo, obsck_BlockTreeEntry::get(entry))) {
        LogError("Failed to read block spent outputs data.");
        return nullptr;
    }
    return obsck_BlockSpentOutputs::create(block_undo);
}

obsck_BlockSpentOutputs* obsck_block_spent_outputs_copy(const obsck_BlockSpentOutputs* block_spent_outputs)
{
    return obsck_BlockSpentOutputs::copy(block_spent_outputs);
}

size_t obsck_block_spent_outputs_count(const obsck_BlockSpentOutputs* block_spent_outputs)
{
    return obsck_BlockSpentOutputs::get(block_spent_outputs)->vtxundo.size();
}

const obsck_TransactionSpentOutputs* obsck_block_spent_outputs_get_transaction_spent_outputs_at(const obsck_BlockSpentOutputs* block_spent_outputs, size_t transaction_index)
{
    assert(transaction_index < obsck_BlockSpentOutputs::get(block_spent_outputs)->vtxundo.size());
    const auto* tx_undo{&obsck_BlockSpentOutputs::get(block_spent_outputs)->vtxundo.at(transaction_index)};
    return obsck_TransactionSpentOutputs::ref(tx_undo);
}

void obsck_block_spent_outputs_destroy(obsck_BlockSpentOutputs* block_spent_outputs)
{
    delete block_spent_outputs;
}

obsck_TransactionSpentOutputs* obsck_transaction_spent_outputs_copy(const obsck_TransactionSpentOutputs* transaction_spent_outputs)
{
    return obsck_TransactionSpentOutputs::copy(transaction_spent_outputs);
}

size_t obsck_transaction_spent_outputs_count(const obsck_TransactionSpentOutputs* transaction_spent_outputs)
{
    return obsck_TransactionSpentOutputs::get(transaction_spent_outputs).vprevout.size();
}

void obsck_transaction_spent_outputs_destroy(obsck_TransactionSpentOutputs* transaction_spent_outputs)
{
    delete transaction_spent_outputs;
}

const obsck_Coin* obsck_transaction_spent_outputs_get_coin_at(const obsck_TransactionSpentOutputs* transaction_spent_outputs, size_t coin_index)
{
    assert(coin_index < obsck_TransactionSpentOutputs::get(transaction_spent_outputs).vprevout.size());
    const Coin* coin{&obsck_TransactionSpentOutputs::get(transaction_spent_outputs).vprevout.at(coin_index)};
    return obsck_Coin::ref(coin);
}

obsck_Coin* obsck_coin_copy(const obsck_Coin* coin)
{
    return obsck_Coin::copy(coin);
}

uint32_t obsck_coin_confirmation_height(const obsck_Coin* coin)
{
    return obsck_Coin::get(coin).nHeight;
}

int obsck_coin_is_coinbase(const obsck_Coin* coin)
{
    return obsck_Coin::get(coin).IsCoinBase() ? 1 : 0;
}

const obsck_TransactionOutput* obsck_coin_get_output(const obsck_Coin* coin)
{
    return obsck_TransactionOutput::ref(&obsck_Coin::get(coin).out);
}

void obsck_coin_destroy(obsck_Coin* coin)
{
    delete coin;
}

int obsck_chainstate_manager_process_block(
    obsck_ChainstateManager* chainman,
    const obsck_Block* block,
    int* _new_block)
{
    bool new_block;
    auto result = obsck_ChainstateManager::get(chainman).m_chainman->ProcessNewBlock(obsck_Block::get(block), /*force_processing=*/true, /*min_pow_checked=*/true, /*new_block=*/&new_block);
    if (_new_block) {
        *_new_block = new_block ? 1 : 0;
    }
    return result ? 0 : -1;
}

obsck_BlockValidationState* obsck_chainstate_manager_process_block_header(
    obsck_ChainstateManager* chainstate_manager,
    const obsck_BlockHeader* header)
{
    try {
        auto& chainman = obsck_ChainstateManager::get(chainstate_manager).m_chainman;

        auto state = obsck_BlockValidationState::create();
        bool result{chainman->ProcessNewBlockHeaders({&obsck_BlockHeader::get(header), 1}, /*min_pow_checked=*/true, obsck_BlockValidationState::get(state))};
        assert(result == obsck_BlockValidationState::get(state).IsValid());
        return state;
    } catch (const std::exception& e) {
        LogError("Failed to process block header: %s", e.what());
        return nullptr;
    }
}

const obsck_Chain* obsck_chainstate_manager_get_active_chain(const obsck_ChainstateManager* chainman)
{
    return obsck_Chain::ref(&WITH_LOCK(obsck_ChainstateManager::get(chainman).m_chainman->GetMutex(), return obsck_ChainstateManager::get(chainman).m_chainman->ActiveChain()));
}

int32_t obsck_chain_get_height(const obsck_Chain* chain)
{
    LOCK(::cs_main);
    return obsck_Chain::get(chain).Height();
}

const obsck_BlockTreeEntry* obsck_chain_get_by_height(const obsck_Chain* chain, int32_t height)
{
    LOCK(::cs_main);
    return obsck_BlockTreeEntry::ref(obsck_Chain::get(chain)[height]);
}

int obsck_chain_contains(const obsck_Chain* chain, const obsck_BlockTreeEntry* entry)
{
    LOCK(::cs_main);
    return obsck_Chain::get(chain).Contains(obsck_BlockTreeEntry::get(entry)) ? 1 : 0;
}

obsck_BlockHeader* obsck_block_header_create(const void* raw_block_header, size_t raw_block_header_len)
{
    assert(raw_block_header != nullptr && raw_block_header_len == 80);
    auto header{std::make_unique<CBlockHeader>()};
    SpanReader stream{std::span{reinterpret_cast<const std::byte*>(raw_block_header), raw_block_header_len}};

    try {
        stream >> *header;
    } catch (...) {
        LogError("Block header decode failed.");
        return nullptr;
    }

    return obsck_BlockHeader::ref(header.release());
}

obsck_BlockHeader* obsck_block_header_copy(const obsck_BlockHeader* header)
{
    return obsck_BlockHeader::copy(header);
}

obsck_BlockHash* obsck_block_header_get_hash(const obsck_BlockHeader* header)
{
    return obsck_BlockHash::create(obsck_BlockHeader::get(header).GetHash());
}

const obsck_BlockHash* obsck_block_header_get_prev_hash(const obsck_BlockHeader* header)
{
    return obsck_BlockHash::ref(&obsck_BlockHeader::get(header).hashPrevBlock);
}

void obsck_block_header_get_merkle_root(const obsck_BlockHeader* header, unsigned char output[32])
{
    std::memcpy(output, obsck_BlockHeader::get(header).hashMerkleRoot.begin(), 32);
}

uint32_t obsck_block_header_get_timestamp(const obsck_BlockHeader* header)
{
    return obsck_BlockHeader::get(header).nTime;
}

uint32_t obsck_block_header_get_bits(const obsck_BlockHeader* header)
{
    return obsck_BlockHeader::get(header).nBits;
}

int32_t obsck_block_header_get_version(const obsck_BlockHeader* header)
{
    return obsck_BlockHeader::get(header).nVersion;
}

uint32_t obsck_block_header_get_nonce(const obsck_BlockHeader* header)
{
    return obsck_BlockHeader::get(header).nNonce;
}

int obsck_block_header_to_bytes(const obsck_BlockHeader* header, unsigned char output[80])
{
    try {
        SpanWriter{std::as_writable_bytes(std::span{output, 80})} << obsck_BlockHeader::get(header);
        return 0;
    } catch (...) {
        return -1;
    }
}

void obsck_block_header_destroy(obsck_BlockHeader* header)
{
    delete header;
}

obsck_ValidationMode obsck_tx_validation_state_get_validation_mode(const obsck_TxValidationState* state_)
{
    const auto& state = obsck_TxValidationState::get(state_);
    if (state.IsValid()) return obsck_ValidationMode_VALID;
    if (state.IsInvalid()) return obsck_ValidationMode_INVALID;
    return obsck_ValidationMode_INTERNAL_ERROR;
}

obsck_TxValidationState* obsck_tx_validation_state_create()
{
    return obsck_TxValidationState::create();
}

obsck_TxValidationResult obsck_tx_validation_state_get_tx_validation_result(const obsck_TxValidationState* state_)
{
    switch (obsck_TxValidationState::get(state_).GetResult()) {
    case TxValidationResult::TX_RESULT_UNSET:        return obsck_TxValidationResult_UNSET;
    case TxValidationResult::TX_CONSENSUS:           return obsck_TxValidationResult_CONSENSUS;
    case TxValidationResult::TX_INPUTS_NOT_STANDARD: return obsck_TxValidationResult_INPUTS_NOT_STANDARD;
    case TxValidationResult::TX_NOT_STANDARD:        return obsck_TxValidationResult_NOT_STANDARD;
    case TxValidationResult::TX_MISSING_INPUTS:      return obsck_TxValidationResult_MISSING_INPUTS;
    case TxValidationResult::TX_PREMATURE_SPEND:     return obsck_TxValidationResult_PREMATURE_SPEND;
    case TxValidationResult::TX_WITNESS_MUTATED:     return obsck_TxValidationResult_WITNESS_MUTATED;
    case TxValidationResult::TX_WITNESS_STRIPPED:    return obsck_TxValidationResult_WITNESS_STRIPPED;
    case TxValidationResult::TX_CONFLICT:            return obsck_TxValidationResult_CONFLICT;
    case TxValidationResult::TX_MEMPOOL_POLICY:      return obsck_TxValidationResult_MEMPOOL_POLICY;
    case TxValidationResult::TX_NO_MEMPOOL:          return obsck_TxValidationResult_NO_MEMPOOL;
    case TxValidationResult::TX_RECONSIDERABLE:      return obsck_TxValidationResult_RECONSIDERABLE;
    case TxValidationResult::TX_UNKNOWN:             return obsck_TxValidationResult_UNKNOWN;
    } // no default case, so the compiler can warn about missing cases
    AssertUnreachable();
}

void obsck_tx_validation_state_destroy(obsck_TxValidationState* state)
{
    delete state;
}

int obsck_transaction_check(const obsck_Transaction* tx, obsck_TxValidationState* validation_state)
{
    auto& state = obsck_TxValidationState::get(validation_state);
    state = TxValidationState{};
    const bool ok = CheckTransaction(*obsck_Transaction::get(tx), state);
    return ok ? 1 : 0;
}

int obsck_set_mock_time(int64_t timestamp)
{
    constexpr int64_t max_time{std::numeric_limits<uint32_t>::max()};
    if (timestamp < 0 || timestamp > max_time) {
        return -1;
    }
    SetMockTime(std::chrono::seconds{timestamp});
    return 0;
}
