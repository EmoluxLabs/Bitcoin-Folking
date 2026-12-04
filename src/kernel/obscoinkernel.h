// Copyright (c) 2024-present The Bitcoin Core developers
// Distributed under the MIT software license, see the accompanying
// file COPYING or http://www.opensource.org/licenses/mit-license.php.

#ifndef OBSCOIN_KERNEL_OBSCOINKERNEL_H
#define OBSCOIN_KERNEL_OBSCOINKERNEL_H

#ifndef __cplusplus
#include <stddef.h>
#include <stdint.h>
#else
#include <cstddef>
#include <cstdint>
#endif // __cplusplus

#ifndef OBSCOINKERNEL_API
    #ifdef OBSCOINKERNEL_BUILD
        #if defined(_WIN32)
            #define OBSCOINKERNEL_API __declspec(dllexport)
        #else
            #define OBSCOINKERNEL_API __attribute__((visibility("default")))
        #endif
    #else
        #if defined(_WIN32) && !defined(OBSCOINKERNEL_STATIC)
            #define OBSCOINKERNEL_API __declspec(dllimport)
        #else
            #define OBSCOINKERNEL_API
        #endif
    #endif
#endif

/**
 * OBSCOINKERNEL_WARN_UNUSED_RESULT is a compiler attribute used to indicate
 * that ignoring a function's return value is almost certainly a bug.
 *
 * It is used in cases such as a resource leak (e.g. an owning handle returned
 * by a *_create or *_copy function), or when the returned value is itself an
 * error/status code. It is not used merely because discarding the result is
 * wasteful, e.g. on getters or predicates.
 */
#if defined(__GNUC__)
    #define OBSCOINKERNEL_WARN_UNUSED_RESULT __attribute__((__warn_unused_result__))
#else
    #define OBSCOINKERNEL_WARN_UNUSED_RESULT
#endif

/**
 * OBSCOINKERNEL_ARG_NONNULL is a compiler attribute used to indicate that
 * certain pointer arguments to a function are not expected to be null.
 *
 * Callers must not pass a null pointer for arguments marked with this attribute,
 * as doing so may result in undefined behavior. This attribute should only be
 * used for arguments where a null pointer is unambiguously a programmer error,
 * such as for opaque handles, and not for pointers to raw input data that might
 * validly be null (e.g., from an empty std::span or std::string).
 */
#if !defined(OBSCOINKERNEL_BUILD) && defined(__GNUC__)
    #define OBSCOINKERNEL_ARG_NONNULL(...) __attribute__((__nonnull__(__VA_ARGS__)))
#else
    #define OBSCOINKERNEL_ARG_NONNULL(...)
#endif

#ifdef __cplusplus
extern "C" {
#endif // __cplusplus

/**
 * @page remarks Remarks
 *
 * @section purpose Purpose
 *
 * This header currently exposes an API for interacting with parts of Obsidian Seal Coin
 * Core's consensus code. Users can validate blocks, iterate the block index,
 * read block and undo data from disk, and validate scripts. The header is
 * unversioned and not stable yet. Users should expect breaking changes. It is
 * also not yet included in releases of Obsidian Seal Coin.
 *
 * @section context Context
 *
 * The library provides a built-in static constant kernel context. This static
 * context offers only limited functionality. It detects and self-checks the
 * correct sha256 implementation, initializes the random number generator and
 * self-checks the secp256k1 static context. It is used internally for
 * otherwise "context-free" operations. This means that the user is not
 * required to initialize their own context before using the library.
 *
 * The user should create their own context for passing it to state-rich validation
 * functions and holding callbacks for kernel events.
 *
 * @section error Error handling
 *
 * Functions communicate an error through their return types, usually returning
 * a nullptr or a status code as documented by the returning function.
 * Additionally, verification functions, e.g. for scripts, may communicate more
 * detailed error information through status code out parameters.
 *
 * Fine-grained validation information is communicated through the validation
 * interface.
 *
 * The kernel notifications issue callbacks for errors. These are usually
 * indicative of a system error. If such an error is issued, it is recommended
 * to halt and tear down the existing kernel objects. Remediating the error may
 * require system intervention by the user.
 *
 * @section pointer Pointer and argument conventions
 *
 * The user is responsible for de-allocating the memory owned by pointers
 * returned by functions. Typically pointers returned by *_create(...) functions
 * can be de-allocated by corresponding *_destroy(...) functions.
 *
 * A function that takes pointer arguments makes no assumptions on their
 * lifetime. Once the function returns the user can safely de-allocate the
 * passed in arguments.
 *
 * Const pointers represent views, and do not transfer ownership. Lifetime
 * guarantees of these objects are described in the respective documentation.
 * Ownership of these resources may be taken by copying. They are typically
 * used for iteration with minimal overhead and require some care by the
 * programmer that their lifetime is not extended beyond that of the original
 * object. The same applies to obsck_StringView.
 *
 * Array lengths follow the pointer argument they describe.
 *
 * @section types Type conventions
 *
 * Fixed-width integer types (e.g. int32_t, uint32_t) are used for data values
 * such as heights. Plain int and unsigned int are used for boolean-like values
 * and flags.
 */

/**
 * A non-owning view of a string. The string is not required to be
 * null-terminated, so always use len to determine its length.
 */
typedef struct {
    const char* data;
    size_t len;
} obsck_StringView;

/**
 * Opaque data structure for holding a transaction.
 */
typedef struct obsck_Transaction obsck_Transaction;

/**
 * Opaque data structure for holding a script pubkey.
 */
typedef struct obsck_ScriptPubkey obsck_ScriptPubkey;

/**
 * Opaque data structure for holding a transaction output.
 */
typedef struct obsck_TransactionOutput obsck_TransactionOutput;

/**
 * Opaque data structure for holding a logging connection.
 *
 * Log entries are delivered to the connection's callback for as long as the
 * connection exists. Entries logged before a connection is created are not
 * delivered. Functions changing the logging settings are global and change
 * the settings for all existing obsck_LoggingConnection instances.
 */
typedef struct obsck_LoggingConnection obsck_LoggingConnection;

/**
 * Opaque data structure for holding the chain parameters.
 *
 * These are eventually placed into a kernel context through the kernel context
 * options. The parameters describe the properties of a chain, and may be
 * instantiated for either mainnet, testnet, signet, or regtest.
 */
typedef struct obsck_ChainParameters obsck_ChainParameters;

/**
 * Opaque data structure for holding options for creating a new kernel context.
 *
 * Once a kernel context has been created from these options, they may be
 * destroyed. The options hold the notification and validation interface
 * callbacks as well as the selected chain type until they are passed to the
 * context. If no options are configured, the context will be instantiated with
 * no callbacks and for mainnet. Their content and scope can be expanded over
 * time.
 */
typedef struct obsck_ContextOptions obsck_ContextOptions;

/**
 * Opaque data structure for holding a kernel context.
 *
 * The kernel context is used to initialize internal state and hold the chain
 * parameters and callbacks for handling error and validation events. Once
 * other validation objects are instantiated from it, the context is kept in
 * memory for the duration of their lifetimes.
 *
 * The processing of validation events is done through an internal task runner
 * owned by the context. It passes events through the registered validation
 * interface callbacks.
 *
 * A constructed context can be safely used from multiple threads.
 */
typedef struct obsck_Context obsck_Context;

/**
 * Opaque data structure for holding a block tree entry.
 *
 * This is a pointer to an element in the block index currently in memory of
 * the chainstate manager. It is valid for the lifetime of the chainstate
 * manager it was retrieved from. The entry is part of a tree-like structure
 * that is maintained internally. Every entry, besides the genesis, points to a
 * single parent. Multiple entries may share a parent, thus forming a tree.
 * Each entry corresponds to a single block and may be used to retrieve its
 * data and validation status.
 */
typedef struct obsck_BlockTreeEntry obsck_BlockTreeEntry;

/**
 * Opaque data structure for holding options for creating a new chainstate
 * manager.
 *
 * The chainstate manager options are used to set some parameters for the
 * chainstate manager.
 */
typedef struct obsck_ChainstateManagerOptions obsck_ChainstateManagerOptions;

/**
 * Opaque data structure for holding a chainstate manager.
 *
 * The chainstate manager is the central object for doing validation tasks as
 * well as retrieving data from the chain. Internally it is a complex data
 * structure with diverse functionality.
 *
 * Its functionality will be more and more exposed in the future.
 */
typedef struct obsck_ChainstateManager obsck_ChainstateManager;

/**
 * Opaque data structure for holding a block.
 */
typedef struct obsck_Block obsck_Block;

/**
 * Opaque data structure for holding the state of a block during validation.
 *
 * Contains information indicating whether validation was successful, and if not
 * which step during block validation failed.
 */
typedef struct obsck_BlockValidationState obsck_BlockValidationState;

/**
 * Opaque data structure for holding the Consensus Params.
 */
typedef struct obsck_ConsensusParams obsck_ConsensusParams;

/**
 * Opaque data structure for holding the currently known best-chain associated
 * with a chainstate.
 */
typedef struct obsck_Chain obsck_Chain;

/**
 * Opaque data structure for holding the state of a transaction during validation.
 *
 * Contains information indicating whether validation was successful, and if not
 * which step during transaction validation failed.
 */
typedef struct obsck_TxValidationState obsck_TxValidationState;

/**
 * Opaque data structure for holding a block's spent outputs.
 *
 * Contains all the previous outputs consumed by all transactions in a specific
 * block. Internally it holds a nested vector. The top level vector has an
 * entry for each transaction in a block (in order of the actual transactions
 * of the block and without the coinbase transaction). This is exposed through
 * @ref obsck_TransactionSpentOutputs. Each obsck_TransactionSpentOutputs is in
 * turn a vector of all the previous outputs of a transaction (in order of
 * their corresponding inputs).
 */
typedef struct obsck_BlockSpentOutputs obsck_BlockSpentOutputs;

/**
 * Opaque data structure for holding a transaction's spent outputs.
 *
 * Holds the coins consumed by a certain transaction. Retrieved through the
 * @ref obsck_BlockSpentOutputs. The coins are in the same order as the
 * transaction's inputs consuming them.
 */
typedef struct obsck_TransactionSpentOutputs obsck_TransactionSpentOutputs;

/**
 * Opaque data structure for holding a coin.
 *
 * Holds information on the @ref obsck_TransactionOutput held within,
 * including the height it was spent at and whether it is a coinbase output.
 */
typedef struct obsck_Coin obsck_Coin;

/**
 * Opaque data structure for holding a block hash.
 *
 * This is a type-safe identifier for a block.
 */
typedef struct obsck_BlockHash obsck_BlockHash;

/**
 * Opaque data structure for holding a transaction input.
 *
 * Holds information on the @ref obsck_TransactionOutPoint, @ref obsck_WitnessStack and script_sig held within.
 */
typedef struct obsck_TransactionInput obsck_TransactionInput;

/**
 * Opaque data structure for holding a witness stack.
 *
 * Holds a sequence of witness stack items.
 */
typedef struct obsck_WitnessStack obsck_WitnessStack;

/**
 * Opaque data structure for holding a transaction out point.
 *
 * Holds the txid and output index it is pointing to.
 */
typedef struct obsck_TransactionOutPoint obsck_TransactionOutPoint;

/**
 * Opaque data structure for holding precomputed transaction data.
 *
 * Reusable when verifying multiple inputs of the same transaction.
 * This avoids recomputing transaction hashes for each input.
 *
 * Required when verifying a taproot input.
 */
typedef struct obsck_PrecomputedTransactionData obsck_PrecomputedTransactionData;

/**
 * Opaque data structure for holding a obsck_Txid.
 *
 * This is a type-safe identifier for a transaction.
 */
typedef struct obsck_Txid obsck_Txid;

/**
 * Opaque data structure for holding a obsck_Wtxid.
 *
 * This is a type-safe identifier for a transaction that commits to witness data.
 */
typedef struct obsck_Wtxid obsck_Wtxid;

/**
 * Opaque data structure for holding a obsck_BlockHeader.
 */
typedef struct obsck_BlockHeader obsck_BlockHeader;

/** Current sync state passed to tip changed callbacks. */
typedef uint8_t obsck_SynchronizationState;
#define obsck_SynchronizationState_INIT_REINDEX ((obsck_SynchronizationState)(0))
#define obsck_SynchronizationState_INIT_DOWNLOAD ((obsck_SynchronizationState)(1))
#define obsck_SynchronizationState_POST_INIT ((obsck_SynchronizationState)(2))

/** Possible warning types issued by validation. */
typedef uint8_t obsck_Warning;
#define obsck_Warning_UNKNOWN_NEW_RULES_ACTIVATED ((obsck_Warning)(0))
#define obsck_Warning_LARGE_WORK_INVALID_CHAIN ((obsck_Warning)(1))

/**
 * A collection of logging categories that may be encountered by kernel code.
 */
typedef uint8_t obsck_LogCategory;
#define obsck_LogCategory_NONE ((obsck_LogCategory)(0)) //!< Not tied to a specific category, e.g. most INFO, WARNING and ERROR entries.
#define obsck_LogCategory_BENCH ((obsck_LogCategory)(1))
#define obsck_LogCategory_BLOCKSTORAGE ((obsck_LogCategory)(2))
#define obsck_LogCategory_COINDB ((obsck_LogCategory)(3))
#define obsck_LogCategory_LEVELDB ((obsck_LogCategory)(4))
#define obsck_LogCategory_MEMPOOL ((obsck_LogCategory)(5))
#define obsck_LogCategory_PRUNE ((obsck_LogCategory)(6))
#define obsck_LogCategory_RAND ((obsck_LogCategory)(7))
#define obsck_LogCategory_REINDEX ((obsck_LogCategory)(8))
#define obsck_LogCategory_VALIDATION ((obsck_LogCategory)(9))
#define obsck_LogCategory_KERNEL ((obsck_LogCategory)(10))
#define obsck_LogCategory_TXPACKAGES ((obsck_LogCategory)(11))
#define obsck_LogCategory_LOCK ((obsck_LogCategory)(12))

/**
 * The severity of a log statement.
 */
typedef uint8_t obsck_LogLevel;
#define obsck_LogLevel_TRACE ((obsck_LogLevel)(0))
#define obsck_LogLevel_DEBUG ((obsck_LogLevel)(1))
#define obsck_LogLevel_INFO ((obsck_LogLevel)(2))
#define obsck_LogLevel_WARNING ((obsck_LogLevel)(3))
#define obsck_LogLevel_ERROR ((obsck_LogLevel)(4))

/**
 * Opaque data structure for holding a log entry.
 *
 * A log entry is passed to the logging callback and is only valid for the
 * duration of the callback. Its fields are read with the obsck_log_entry_get_*
 * functions. Strings returned by these functions are only valid for the
 * lifetime of the obsck_LogEntry.
 */
typedef struct obsck_LogEntry obsck_LogEntry;

/** Callback function types */

/**
 * Function signature for a logging callback. Receives kernel log entries at or
 * above the minimum level (see @ref obsck_logging_set_min_level) while its
 * obsck_LoggingConnection exists.
 *
 * The callback may be invoked from any thread. Invocations are serialized: no
 * two invocations run at the same time, and destroying a obsck_LoggingConnection
 * waits for an in-flight invocation of its callback to return. The callback may
 * call the obsck_log_entry_get_* functions on @p entry. It must not call any
 * other kernel API function (this may deadlock), and should return quickly
 * since it blocks every kernel thread that logs.
 *
 * @param[in] user_data User-defined opaque structure.
 * @param[in] entry     Log entry. Valid only for the duration of the callback.
 */
typedef void (*obsck_LogCallback)(void* user_data, const obsck_LogEntry* entry);

/**
 * Function signature for freeing user data.
 */
typedef void (*obsck_DestroyCallback)(void* user_data);

/**
 * Function signatures for the kernel notifications.
 */
typedef void (*obsck_NotifyBlockTip)(void* user_data, obsck_SynchronizationState state, const obsck_BlockTreeEntry* entry, double verification_progress);
typedef void (*obsck_NotifyHeaderTip)(void* user_data, obsck_SynchronizationState state, int64_t height, int64_t timestamp, int presync);
typedef void (*obsck_NotifyProgress)(void* user_data, const char* title, size_t title_len, int progress_percent, int resume_possible);
typedef void (*obsck_NotifyWarningSet)(void* user_data, obsck_Warning warning, const char* message, size_t message_len);
typedef void (*obsck_NotifyWarningUnset)(void* user_data, obsck_Warning warning);
typedef void (*obsck_NotifyFlushError)(void* user_data, const char* message, size_t message_len);
typedef void (*obsck_NotifyFatalError)(void* user_data, const char* message, size_t message_len);

/**
 * Function signatures for the validation interface.
 */
typedef void (*obsck_ValidationInterfaceBlockChecked)(void* user_data, obsck_Block* block, const obsck_BlockValidationState* state);
typedef void (*obsck_ValidationInterfacePoWValidBlock)(void* user_data, obsck_Block* block, const obsck_BlockTreeEntry* entry);
typedef void (*obsck_ValidationInterfaceBlockConnected)(void* user_data, obsck_Block* block, const obsck_BlockTreeEntry* entry);
typedef void (*obsck_ValidationInterfaceBlockDisconnected)(void* user_data, obsck_Block* block, const obsck_BlockTreeEntry* entry);

/**
 * Function signature for serializing data.
 *
 * @param[in] bytes    The data to write. Can be null if size is 0.
 * @param[in] size     The number of bytes in the data.
 * @param[in] userdata Holds the user-defined opaque structure that was given
 *                     with the writer.
 * @return             0 on success.
 */
typedef int (*obsck_WriteBytes)(const void* bytes, size_t size, void* userdata);

/**
 * Whether a validated data structure is valid, invalid, or an error was
 * encountered during processing.
 */
typedef uint8_t obsck_ValidationMode;
#define obsck_ValidationMode_VALID ((obsck_ValidationMode)(0))
#define obsck_ValidationMode_INVALID ((obsck_ValidationMode)(1))
#define obsck_ValidationMode_INTERNAL_ERROR ((obsck_ValidationMode)(2))

/**
 * A granular "reason" why a block was invalid.
 */
typedef uint32_t obsck_BlockValidationResult;
#define obsck_BlockValidationResult_UNSET ((obsck_BlockValidationResult)(0))           //!< initial value. Block has not yet been rejected
#define obsck_BlockValidationResult_CONSENSUS ((obsck_BlockValidationResult)(1))       //!< invalid by consensus rules (excluding any below reasons)
#define obsck_BlockValidationResult_CACHED_INVALID ((obsck_BlockValidationResult)(2))  //!< this block was cached as being invalid and we didn't store the reason why
#define obsck_BlockValidationResult_INVALID_HEADER ((obsck_BlockValidationResult)(3))  //!< invalid proof of work or time too old
#define obsck_BlockValidationResult_MUTATED ((obsck_BlockValidationResult)(4))         //!< the block's data didn't match the data committed to by the PoW
#define obsck_BlockValidationResult_MISSING_PREV ((obsck_BlockValidationResult)(5))    //!< We don't have the previous block the checked one is built on
#define obsck_BlockValidationResult_INVALID_PREV ((obsck_BlockValidationResult)(6))    //!< A block this one builds on is invalid
#define obsck_BlockValidationResult_TIME_FUTURE ((obsck_BlockValidationResult)(7))     //!< block timestamp was > 2 hours in the future (or our clock is bad)
#define obsck_BlockValidationResult_HEADER_LOW_WORK ((obsck_BlockValidationResult)(8)) //!< the block header may be on a too-little-work chain

/**
 * Indicates the reason why a transaction failed validation. The subset of
 * values reachable depends on which validation function was used.
 */
typedef uint32_t obsck_TxValidationResult;
#define obsck_TxValidationResult_UNSET               ((obsck_TxValidationResult)(0))  //!< initial value. Tx has not yet been rejected
#define obsck_TxValidationResult_CONSENSUS           ((obsck_TxValidationResult)(1))  //!< invalid by consensus rules
#define obsck_TxValidationResult_INPUTS_NOT_STANDARD ((obsck_TxValidationResult)(2))  //!< inputs (covered by txid) failed policy rules
#define obsck_TxValidationResult_NOT_STANDARD        ((obsck_TxValidationResult)(3))  //!< otherwise didn't meet local policy rules
#define obsck_TxValidationResult_MISSING_INPUTS      ((obsck_TxValidationResult)(4))  //!< transaction was missing some of its inputs
#define obsck_TxValidationResult_PREMATURE_SPEND     ((obsck_TxValidationResult)(5))  //!< transaction spends a coinbase too early, or violates locktime/sequence locks
#define obsck_TxValidationResult_WITNESS_MUTATED     ((obsck_TxValidationResult)(6))  //!< witness may have been malleated or is prior to SegWit activation
#define obsck_TxValidationResult_WITNESS_STRIPPED    ((obsck_TxValidationResult)(7))  //!< transaction is missing a witness
#define obsck_TxValidationResult_CONFLICT            ((obsck_TxValidationResult)(8))  //!< tx already in mempool or conflicts with a tx in the chain
#define obsck_TxValidationResult_MEMPOOL_POLICY      ((obsck_TxValidationResult)(9))  //!< violated mempool's fee/size/descendant/RBF/etc limits
#define obsck_TxValidationResult_NO_MEMPOOL          ((obsck_TxValidationResult)(10)) //!< this node does not have a mempool so can't validate the transaction
#define obsck_TxValidationResult_RECONSIDERABLE      ((obsck_TxValidationResult)(11)) //!< fails some policy, but might be acceptable if submitted in a (different) package
#define obsck_TxValidationResult_UNKNOWN             ((obsck_TxValidationResult)(12)) //!< transaction was not validated because package failed

/**
 * Holds the validation interface callbacks. The user data pointer may be used
 * to point to user-defined structures to make processing the validation
 * callbacks easier. Note that these callbacks block any further validation
 * execution when they are called.
 */
typedef struct {
    void* user_data;                                              //!< Holds a user-defined opaque structure that is passed to the validation
                                                                  //!< interface callbacks. If user_data_destroy is also defined ownership of the
                                                                  //!< user_data is passed to the created context options and subsequently context.
    obsck_DestroyCallback user_data_destroy;                       //!< Frees the provided user data structure.
    obsck_ValidationInterfaceBlockChecked block_checked;           //!< Called when a new block has been fully validated. Contains the
                                                                  //!< result of its validation.
    obsck_ValidationInterfacePoWValidBlock pow_valid_block;        //!< Called when a new block extends the header chain and has a valid transaction
                                                                  //!< and segwit merkle root.
    obsck_ValidationInterfaceBlockConnected block_connected;       //!< Called when a block is valid and has now been connected to the best chain.
    obsck_ValidationInterfaceBlockDisconnected block_disconnected; //!< Called during a re-org when a block has been removed from the best chain.
} obsck_ValidationInterfaceCallbacks;

/**
 * A struct for holding the kernel notification callbacks. The user data
 * pointer may be used to point to user-defined structures to make processing
 * the notifications easier.
 *
 * If user_data_destroy is provided, the kernel will automatically call this
 * callback to clean up user_data when the notification interface object is destroyed.
 * If user_data_destroy is NULL, it is the user's responsibility to ensure that
 * the user_data outlives the kernel objects. Notifications can
 * occur even as kernel objects are deleted, so care has to be taken to ensure
 * safe unwinding.
 */
typedef struct {
    void* user_data;                        //!< Holds a user-defined opaque structure that is passed to the notification callbacks.
                                            //!< If user_data_destroy is also defined ownership of the user_data is passed to the
                                            //!< created context options and subsequently context.
    obsck_DestroyCallback user_data_destroy; //!< Frees the provided user data structure.
    obsck_NotifyBlockTip block_tip;          //!< The chain's tip was updated to the provided block entry.
    obsck_NotifyHeaderTip header_tip;        //!< A new best block header was added.
    obsck_NotifyProgress progress;           //!< Reports on current block synchronization progress.
    obsck_NotifyWarningSet warning_set;      //!< A warning issued by the kernel library during validation.
    obsck_NotifyWarningUnset warning_unset;  //!< A previous condition leading to the issuance of a warning is no longer given.
    obsck_NotifyFlushError flush_error;      //!< An error encountered when flushing data to disk.
    obsck_NotifyFatalError fatal_error;      //!< An unrecoverable system error encountered by the library.
} obsck_NotificationInterfaceCallbacks;

/**
 * A collection of status codes that may be issued by the script verify function.
 */
typedef uint8_t obsck_ScriptVerifyStatus;
#define obsck_ScriptVerifyStatus_OK ((obsck_ScriptVerifyStatus)(0))
#define obsck_ScriptVerifyStatus_ERROR_INVALID_FLAGS_COMBINATION ((obsck_ScriptVerifyStatus)(1)) //!< The flags were combined in an invalid way.
#define obsck_ScriptVerifyStatus_ERROR_SPENT_OUTPUTS_REQUIRED ((obsck_ScriptVerifyStatus)(2))    //!< The taproot flag was set, so valid spent_outputs have to be provided.

/**
 * Script verification flags that may be composed with each other.
 */
typedef uint32_t obsck_ScriptVerificationFlags;
#define obsck_ScriptVerificationFlags_NONE ((obsck_ScriptVerificationFlags)(0))
#define obsck_ScriptVerificationFlags_P2SH ((obsck_ScriptVerificationFlags)(1U << 0))                 //!< evaluate P2SH (BIP16) subscripts
#define obsck_ScriptVerificationFlags_DERSIG ((obsck_ScriptVerificationFlags)(1U << 2))               //!< enforce strict DER (BIP66) compliance
#define obsck_ScriptVerificationFlags_NULLDUMMY ((obsck_ScriptVerificationFlags)(1U << 4))            //!< enforce NULLDUMMY (BIP147)
#define obsck_ScriptVerificationFlags_CHECKLOCKTIMEVERIFY ((obsck_ScriptVerificationFlags)(1U << 9))  //!< enable CHECKLOCKTIMEVERIFY (BIP65)
#define obsck_ScriptVerificationFlags_CHECKSEQUENCEVERIFY ((obsck_ScriptVerificationFlags)(1U << 10)) //!< enable CHECKSEQUENCEVERIFY (BIP112)
#define obsck_ScriptVerificationFlags_WITNESS ((obsck_ScriptVerificationFlags)(1U << 11))             //!< enable WITNESS (BIP141)
#define obsck_ScriptVerificationFlags_TAPROOT ((obsck_ScriptVerificationFlags)(1U << 17))             //!< enable TAPROOT (BIPs 341 & 342)
#define obsck_ScriptVerificationFlags_ALL ((obsck_ScriptVerificationFlags)(obsck_ScriptVerificationFlags_P2SH |                \
                                                                         obsck_ScriptVerificationFlags_DERSIG |              \
                                                                         obsck_ScriptVerificationFlags_NULLDUMMY |           \
                                                                         obsck_ScriptVerificationFlags_CHECKLOCKTIMEVERIFY | \
                                                                         obsck_ScriptVerificationFlags_CHECKSEQUENCEVERIFY | \
                                                                         obsck_ScriptVerificationFlags_WITNESS |             \
                                                                         obsck_ScriptVerificationFlags_TAPROOT))

typedef uint8_t obsck_ChainType;
#define obsck_ChainType_MAINNET ((obsck_ChainType)(0))
#define obsck_ChainType_TESTNET ((obsck_ChainType)(1))
#define obsck_ChainType_TESTNET_4 ((obsck_ChainType)(2))
#define obsck_ChainType_SIGNET ((obsck_ChainType)(3))
#define obsck_ChainType_REGTEST ((obsck_ChainType)(4))

/** @name TxValidationState
 *  Introspection for transaction validation state.
 */
///@{

/**
 * Create a new obsck_TxValidationState.
 */
OBSCOINKERNEL_API obsck_TxValidationState* OBSCOINKERNEL_WARN_UNUSED_RESULT obsck_tx_validation_state_create();

/**
 * Returns the validation mode from an opaque obsck_TxValidationState pointer.
 */
OBSCOINKERNEL_API obsck_ValidationMode obsck_tx_validation_state_get_validation_mode(
    const obsck_TxValidationState* state) OBSCOINKERNEL_ARG_NONNULL(1);

/**
 * Returns the validation result from an opaque obsck_TxValidationState pointer.
 *
 * obsck_transaction_check currently produces only obsck_TxValidationResult_UNSET
 * for valid transactions and obsck_TxValidationResult_CONSENSUS for invalid
 * ones. Other values remain exposed for forward compatibility with higher-level
 * validation entry points.
 */
OBSCOINKERNEL_API obsck_TxValidationResult obsck_tx_validation_state_get_tx_validation_result(
    const obsck_TxValidationState* state) OBSCOINKERNEL_ARG_NONNULL(1);

/**
 * Destroy the obsck_TxValidationState.
 */
OBSCOINKERNEL_API void obsck_tx_validation_state_destroy(obsck_TxValidationState* state);

///@}

/** @name Transaction
 * Functions for working with transactions.
 */
///@{

/**
 * @brief Create a new transaction from the serialized data.
 *
 * @param[in] raw_transaction     Serialized transaction.
 * @param[in] raw_transaction_len Length of the serialized transaction.
 * @return                        The transaction, or null on error.
 */
OBSCOINKERNEL_API obsck_Transaction* OBSCOINKERNEL_WARN_UNUSED_RESULT obsck_transaction_create(
    const void* raw_transaction, size_t raw_transaction_len);

/**
 * @brief Copy a transaction. Transactions are reference counted, so this just
 * increments the reference count.
 *
 * @param[in] transaction Non-null.
 * @return                The copied transaction.
 */
OBSCOINKERNEL_API obsck_Transaction* OBSCOINKERNEL_WARN_UNUSED_RESULT obsck_transaction_copy(
    const obsck_Transaction* transaction) OBSCOINKERNEL_ARG_NONNULL(1);

/**
 * @brief Serializes the transaction through the passed in callback to bytes.
 * This is consensus serialization that is also used for the P2P network.
 *
 * @param[in] transaction Non-null.
 * @param[in] writer      Non-null, callback to a write bytes function.
 * @param[in] user_data   Holds a user-defined opaque structure that will be
 *                        passed back through the writer callback.
 * @return                0 on success.
 */
OBSCOINKERNEL_API int OBSCOINKERNEL_WARN_UNUSED_RESULT obsck_transaction_to_bytes(
    const obsck_Transaction* transaction,
    obsck_WriteBytes writer,
    void* user_data) OBSCOINKERNEL_ARG_NONNULL(1, 2);

/**
 * @brief Get the number of outputs of a transaction.
 *
 * @param[in] transaction Non-null.
 * @return                The number of outputs.
 */
OBSCOINKERNEL_API size_t obsck_transaction_count_outputs(
    const obsck_Transaction* transaction) OBSCOINKERNEL_ARG_NONNULL(1);

/**
 * @brief Get the transaction outputs at the provided index. The returned
 * transaction output is not owned and depends on the lifetime of the
 * transaction.
 *
 * @param[in] transaction  Non-null.
 * @param[in] output_index The index of the transaction output to be retrieved.
 * @return                 The transaction output
 */
OBSCOINKERNEL_API const obsck_TransactionOutput* obsck_transaction_get_output_at(
    const obsck_Transaction* transaction, size_t output_index) OBSCOINKERNEL_ARG_NONNULL(1);

/**
 * @brief Get the transaction input at the provided index. The returned
 * transaction input is not owned and depends on the lifetime of the
 * transaction.
 *
 * @param[in] transaction Non-null.
 * @param[in] input_index The index of the transaction input to be retrieved.
 * @return                 The transaction input
 */
OBSCOINKERNEL_API const obsck_TransactionInput* obsck_transaction_get_input_at(
    const obsck_Transaction* transaction, size_t input_index) OBSCOINKERNEL_ARG_NONNULL(1);

/**
 * @brief Get the number of inputs of a transaction.
 *
 * @param[in] transaction Non-null.
 * @return                The number of inputs.
 */
OBSCOINKERNEL_API size_t obsck_transaction_count_inputs(
    const obsck_Transaction* transaction) OBSCOINKERNEL_ARG_NONNULL(1);

/**
 * @brief Get a transaction's version.
 *
 * @param[in] transaction Non-null.
 * @return                The version.
 */
OBSCOINKERNEL_API uint32_t obsck_transaction_get_version(
    const obsck_Transaction* transaction) OBSCOINKERNEL_ARG_NONNULL(1);

/**
 * @brief Get a transaction's nLockTime value.
 *
 * @param[in] transaction Non-null.
 * @return                The nLockTime value.
 */
OBSCOINKERNEL_API uint32_t obsck_transaction_get_locktime(
    const obsck_Transaction* transaction) OBSCOINKERNEL_ARG_NONNULL(1);

/**
 * @brief Get the txid of a transaction. The returned txid is not owned and
 * depends on the lifetime of the transaction.
 *
 * @param[in] transaction Non-null.
 * @return                The txid.
 */
OBSCOINKERNEL_API const obsck_Txid* obsck_transaction_get_txid(
    const obsck_Transaction* transaction) OBSCOINKERNEL_ARG_NONNULL(1);

/**
 * @brief Check whether a transaction has witness data.
 *
 * @param[in] transaction Non-null.
 * @return                1 if the transaction has witness data, 0 if not.
 */
OBSCOINKERNEL_API int obsck_transaction_has_witness(
    const obsck_Transaction* transaction) OBSCOINKERNEL_ARG_NONNULL(1);

/**
 * @brief Get the wtxid of a transaction. The returned wtxid is not owned and
 * depends on the lifetime of the transaction.
 *
 * @param[in] transaction Non-null.
 * @return                The wtxid.
 */
OBSCOINKERNEL_API const obsck_Wtxid* obsck_transaction_get_wtxid(
    const obsck_Transaction* transaction) OBSCOINKERNEL_ARG_NONNULL(1);

/**
 * @brief Run context-free consensus validation on a obsck_Transaction.
 *
 * Performs basic structural consensus checks (consensus/tx_check::CheckTransaction)
 * without requiring blockchain state.
 *
 * @param[in]  tx               Non-null, the transaction to validate.
 * @param[out] validation_state Non-null, previously created with
 *                              obsck_tx_validation_state_create.
 *                              Overwritten in-place with the validation
 *                              result.
 * @return                      1 if valid, 0 if invalid.
 * @note                        Only obsck_TxValidationResult_UNSET and
 *                              obsck_TxValidationResult_CONSENSUS are
 *                              reachable via this function.
 */
OBSCOINKERNEL_API int obsck_transaction_check(
    const obsck_Transaction* tx,
    obsck_TxValidationState* validation_state) OBSCOINKERNEL_ARG_NONNULL(1, 2);

/**
 * Destroy the transaction.
 */
OBSCOINKERNEL_API void obsck_transaction_destroy(obsck_Transaction* transaction);

///@}

/** @name PrecomputedTransactionData
 * Functions for working with precomputed transaction data.
 */
///@{

/**
 * @brief Create precomputed transaction data for script verification.
 *
 * @param[in] tx_to             Non-null.
 * @param[in] spent_outputs     Nullable for non-taproot verification. Points to an array of
 *                              outputs spent by the transaction.
 * @param[in] spent_outputs_len Length of the spent_outputs array.
 * @return                      The precomputed data, or null on error.
 */
OBSCOINKERNEL_API obsck_PrecomputedTransactionData* OBSCOINKERNEL_WARN_UNUSED_RESULT obsck_precomputed_transaction_data_create(
    const obsck_Transaction* tx_to,
    const obsck_TransactionOutput** spent_outputs, size_t spent_outputs_len) OBSCOINKERNEL_ARG_NONNULL(1);

/**
 * @brief Copy precomputed transaction data.
 *
 * @param[in] precomputed_txdata Non-null.
 * @return                       The copied precomputed transaction data.
 */
OBSCOINKERNEL_API obsck_PrecomputedTransactionData* OBSCOINKERNEL_WARN_UNUSED_RESULT obsck_precomputed_transaction_data_copy(
    const obsck_PrecomputedTransactionData* precomputed_txdata) OBSCOINKERNEL_ARG_NONNULL(1);

/**
 * Destroy the precomputed transaction data.
 */
OBSCOINKERNEL_API void obsck_precomputed_transaction_data_destroy(obsck_PrecomputedTransactionData* precomputed_txdata);

///@}

/** @name ScriptPubkey
 * Functions for working with script pubkeys.
 */
///@{

/**
 * @brief Create a script pubkey from serialized data.
 * @param[in] script_pubkey     Serialized script pubkey.
 * @param[in] script_pubkey_len Length of the script pubkey data.
 * @return                      The script pubkey.
 */
OBSCOINKERNEL_API obsck_ScriptPubkey* OBSCOINKERNEL_WARN_UNUSED_RESULT obsck_script_pubkey_create(
    const void* script_pubkey, size_t script_pubkey_len);

/**
 * @brief Copy a script pubkey.
 *
 * @param[in] script_pubkey Non-null.
 * @return                  The copied script pubkey.
 */
OBSCOINKERNEL_API obsck_ScriptPubkey* OBSCOINKERNEL_WARN_UNUSED_RESULT obsck_script_pubkey_copy(
    const obsck_ScriptPubkey* script_pubkey) OBSCOINKERNEL_ARG_NONNULL(1);

/**
 * @brief Verify if the input at input_index of tx_to spends the script pubkey
 * under the constraints specified by flags. If the
 * `obsck_ScriptVerificationFlags_WITNESS` flag is set in the flags bitfield, the
 * amount parameter is used. If the taproot flag is set, the precomputed data
 * must contain the spent outputs.
 *
 * @param[in] script_pubkey      Non-null, script pubkey to be spent.
 * @param[in] amount             Amount of the script pubkey's associated output. May be zero if
 *                               the witness flag is not set.
 * @param[in] tx_to              Non-null, transaction spending the script_pubkey.
 * @param[in] precomputed_txdata Nullable if the taproot flag is not set. Otherwise, precomputed data
 *                               for tx_to with the spent outputs must be provided.
 * @param[in] input_index        Index of the input in tx_to spending the script_pubkey.
 * @param[in] flags              Bitfield of obsck_ScriptVerificationFlags controlling validation constraints.
 * @param[out] status            Nullable, will be set to an error code if the operation fails, or OK otherwise.
 * @return                       1 if the script is valid, 0 otherwise.
 */
OBSCOINKERNEL_API int OBSCOINKERNEL_WARN_UNUSED_RESULT obsck_script_pubkey_verify(
    const obsck_ScriptPubkey* script_pubkey,
    int64_t amount,
    const obsck_Transaction* tx_to,
    const obsck_PrecomputedTransactionData* precomputed_txdata,
    unsigned int input_index,
    obsck_ScriptVerificationFlags flags,
    obsck_ScriptVerifyStatus* status) OBSCOINKERNEL_ARG_NONNULL(1, 3);

/**
 * @brief Serializes the script pubkey through the passed in callback to bytes.
 *
 * @param[in] script_pubkey Non-null.
 * @param[in] writer        Non-null, callback to a write bytes function.
 * @param[in] user_data     Holds a user-defined opaque structure that will be
 *                          passed back through the writer callback.
 * @return                  0 on success.
 */
OBSCOINKERNEL_API int OBSCOINKERNEL_WARN_UNUSED_RESULT obsck_script_pubkey_to_bytes(
    const obsck_ScriptPubkey* script_pubkey,
    obsck_WriteBytes writer,
    void* user_data) OBSCOINKERNEL_ARG_NONNULL(1, 2);

/**
 * Destroy the script pubkey.
 */
OBSCOINKERNEL_API void obsck_script_pubkey_destroy(obsck_ScriptPubkey* script_pubkey);

///@}

/** @name TransactionOutput
 * Functions for working with transaction outputs.
 */
///@{

/**
 * @brief Create a transaction output from a script pubkey and an amount.
 *
 * @param[in] script_pubkey Non-null.
 * @param[in] amount        The amount associated with the script pubkey for this output.
 * @return                  The transaction output.
 */
OBSCOINKERNEL_API obsck_TransactionOutput* OBSCOINKERNEL_WARN_UNUSED_RESULT obsck_transaction_output_create(
    const obsck_ScriptPubkey* script_pubkey,
    int64_t amount) OBSCOINKERNEL_ARG_NONNULL(1);

/**
 * @brief Get the script pubkey of the output. The returned
 * script pubkey is not owned and depends on the lifetime of the
 * transaction output.
 *
 * @param[in] transaction_output Non-null.
 * @return                       The script pubkey.
 */
OBSCOINKERNEL_API const obsck_ScriptPubkey* obsck_transaction_output_get_script_pubkey(
    const obsck_TransactionOutput* transaction_output) OBSCOINKERNEL_ARG_NONNULL(1);

/**
 * @brief Get the amount in the output.
 *
 * @param[in] transaction_output Non-null.
 * @return                       The amount.
 */
OBSCOINKERNEL_API int64_t obsck_transaction_output_get_amount(
    const obsck_TransactionOutput* transaction_output) OBSCOINKERNEL_ARG_NONNULL(1);

/**
 *  @brief Copy a transaction output.
 *
 *  @param[in] transaction_output Non-null.
 *  @return                       The copied transaction output.
 */
OBSCOINKERNEL_API obsck_TransactionOutput* OBSCOINKERNEL_WARN_UNUSED_RESULT obsck_transaction_output_copy(
    const obsck_TransactionOutput* transaction_output) OBSCOINKERNEL_ARG_NONNULL(1);

/**
 * Destroy the transaction output.
 */
OBSCOINKERNEL_API void obsck_transaction_output_destroy(obsck_TransactionOutput* transaction_output);

///@}

/** @name Logging
 * Logging-related functions.
 */
///@{

/**
 * @brief Set the minimum log level. Messages below this level are not delivered
 * to logging callbacks. Defaults to Info.
 *
 * This changes a global setting and will affect all existing @ref
 * obsck_LoggingConnection instances.
 *
 * @param[in] level Minimum log level.
 */
OBSCOINKERNEL_API void obsck_logging_set_min_level(obsck_LogLevel level);

/**
 * @brief Start logging messages through the provided callback.
 *
 * @param[in] log_callback               Non-null, function through which log entries will be delivered.
 * @param[in] user_data                  Nullable, holds a user-defined opaque structure. Is passed back
 *                                       to the user through the callback. If the user_data_destroy_callback
 *                                       is also defined it is assumed that ownership of the user_data is passed
 *                                       to the created logging connection.
 * @param[in] user_data_destroy_callback Nullable, function for freeing the user data. Not called
 *                                       if user_data is null.
 * @return                               A new kernel logging connection, or null on error. On error,
 *                                       user_data_destroy_callback is invoked if both it and user_data
 *                                       are non-null.
 */
OBSCOINKERNEL_API obsck_LoggingConnection* OBSCOINKERNEL_WARN_UNUSED_RESULT obsck_logging_connection_create(
    obsck_LogCallback log_callback,
    void* user_data,
    obsck_DestroyCallback user_data_destroy_callback) OBSCOINKERNEL_ARG_NONNULL(1);

/**
 * Stop logging and destroy the logging connection.
 */
OBSCOINKERNEL_API void obsck_logging_connection_destroy(obsck_LoggingConnection* logging_connection);

/**
 * @brief Get the message text from a obsck_LogEntry. The message is not escaped,
 * so it may contain newlines and other control characters.
 *
 * @param[in] entry Non-null obsck_LogEntry
 * @return          Message text
 */
OBSCOINKERNEL_API obsck_StringView obsck_log_entry_get_message(
    const obsck_LogEntry* entry) OBSCOINKERNEL_ARG_NONNULL(1);

/**
 * @brief Get the name of the thread that produced the log message.
 *
 * @param[in] entry Non-null obsck_LogEntry
 * @return          Thread name
 */
OBSCOINKERNEL_API obsck_StringView obsck_log_entry_get_thread_name(
    const obsck_LogEntry* entry) OBSCOINKERNEL_ARG_NONNULL(1);

/**
 * @brief Get the wall-clock time when the entry was logged.
 *
 * @param[in] entry Non-null obsck_LogEntry
 * @return          Nanoseconds since the Unix epoch
 */
OBSCOINKERNEL_API int64_t obsck_log_entry_get_timestamp_ns(
    const obsck_LogEntry* entry) OBSCOINKERNEL_ARG_NONNULL(1);

/**
 * @brief Get the mock time in effect when the entry was logged.
 *
 * @param[in] entry Non-null obsck_LogEntry
 * @return          Seconds since the Unix epoch, or 0 if no mock time is set
 *                  (see obsck_set_mock_time)
 */
OBSCOINKERNEL_API int64_t obsck_log_entry_get_mocktime_s(
    const obsck_LogEntry* entry) OBSCOINKERNEL_ARG_NONNULL(1);

/**
 * @brief Get the name of the source file that produced the log statement.
 *
 * @param[in] entry Non-null obsck_LogEntry
 * @return          File name
 */
OBSCOINKERNEL_API obsck_StringView obsck_log_entry_get_file_name(
    const obsck_LogEntry* entry) OBSCOINKERNEL_ARG_NONNULL(1);

/**
 * @brief Get the name of the function that produced the log statement.
 *
 * @param[in] entry Non-null obsck_LogEntry
 * @return          Function name
 */
OBSCOINKERNEL_API obsck_StringView obsck_log_entry_get_function_name(
    const obsck_LogEntry* entry) OBSCOINKERNEL_ARG_NONNULL(1);

/**
 * @brief Get the line number of the source code that produced the log statement.
 *
 * @param[in] entry Non-null obsck_LogEntry
 * @return          Line number
 */
OBSCOINKERNEL_API uint32_t obsck_log_entry_get_line(
    const obsck_LogEntry* entry) OBSCOINKERNEL_ARG_NONNULL(1);

/**
 * @brief Get the severity level of the log entry.
 *
 * @param[in] entry Non-null obsck_LogEntry
 * @return          Log level
 */
OBSCOINKERNEL_API obsck_LogLevel obsck_log_entry_get_level(
    const obsck_LogEntry* entry) OBSCOINKERNEL_ARG_NONNULL(1);

/**
 * @brief Get the category of the log entry.
 *
 * @param[in] entry Non-null obsck_LogEntry
 * @return          Log category
 */
OBSCOINKERNEL_API obsck_LogCategory obsck_log_entry_get_category(
    const obsck_LogEntry* entry) OBSCOINKERNEL_ARG_NONNULL(1);

///@}

/** @name ChainParameters
 * Functions for working with chain parameters.
 */
///@{

/**
 * @brief Creates a chain parameters struct with default parameters based on the
 * passed in chain type.
 *
 * @param[in] chain_type Controls the chain parameters type created.
 * @return               An allocated chain parameters opaque struct.
 */
OBSCOINKERNEL_API obsck_ChainParameters* OBSCOINKERNEL_WARN_UNUSED_RESULT obsck_chain_parameters_create(
    obsck_ChainType chain_type);

/**
 * @brief Create a signet chain parameters struct with a user-provided
 * challenge.
 *
 * @param[in] challenge     The signet challenge value. Blocks must satisfy it in
 *                          order to be valid.
 * @param[in] challenge_len The length of the signet challenge.
 * @return                  An allocated chain parameters opaque struct.
 */
OBSCOINKERNEL_API obsck_ChainParameters* OBSCOINKERNEL_WARN_UNUSED_RESULT obsck_chain_parameters_create_signet(
    const void* challenge, size_t challenge_len);

/**
 * Copy the chain parameters.
 */
OBSCOINKERNEL_API obsck_ChainParameters* OBSCOINKERNEL_WARN_UNUSED_RESULT obsck_chain_parameters_copy(
    const obsck_ChainParameters* chain_parameters) OBSCOINKERNEL_ARG_NONNULL(1);

/**
 * @brief Get obsck_ConsensusParams from obsck_ChainParameters. The returned
 * obsck_ConsensusParams pointer is valid only for the lifetime of the
 * obsck_ChainParameters object and must not be destroyed by the caller.
 *
 * @param[in] chain_parameters  Non-null.
 * @return                      The obsck_ConsensusParams.
 */
OBSCOINKERNEL_API const obsck_ConsensusParams* obsck_chain_parameters_get_consensus_params(
    const obsck_ChainParameters* chain_parameters) OBSCOINKERNEL_ARG_NONNULL(1);

/**
 * Destroy the chain parameters.
 */
OBSCOINKERNEL_API void obsck_chain_parameters_destroy(obsck_ChainParameters* chain_parameters);

///@}

/** @name ContextOptions
 * Functions for working with context options.
 */
///@{

/**
 * Creates an empty context options.
 */
OBSCOINKERNEL_API obsck_ContextOptions* OBSCOINKERNEL_WARN_UNUSED_RESULT obsck_context_options_create();

/**
 * @brief Sets the chain params for the context options. The context created
 * with the options will be configured for these chain parameters.
 *
 * @param[in] context_options  Non-null, previously created by @ref obsck_context_options_create.
 * @param[in] chain_parameters Is set to the context options.
 */
OBSCOINKERNEL_API void obsck_context_options_set_chainparams(
    obsck_ContextOptions* context_options,
    const obsck_ChainParameters* chain_parameters) OBSCOINKERNEL_ARG_NONNULL(1, 2);

/**
 * @brief Set the kernel notifications for the context options. The context
 * created with the options will be configured with these notifications.
 *
 * @param[in] context_options Non-null, previously created by @ref obsck_context_options_create.
 * @param[in] notifications   Is set to the context options.
 */
OBSCOINKERNEL_API void obsck_context_options_set_notifications(
    obsck_ContextOptions* context_options,
    obsck_NotificationInterfaceCallbacks notifications) OBSCOINKERNEL_ARG_NONNULL(1);

/**
 * @brief Set the validation interface callbacks for the context options. The
 * context created with the options will be configured for these validation
 * interface callbacks. The callbacks will then be triggered from validation
 * events issued by the chainstate manager created from the same context.
 *
 * @param[in] context_options                Non-null, previously created with obsck_context_options_create.
 * @param[in] validation_interface_callbacks The callbacks used for passing validation information to the
 *                                           user.
 */
OBSCOINKERNEL_API void obsck_context_options_set_validation_interface(
    obsck_ContextOptions* context_options,
    obsck_ValidationInterfaceCallbacks validation_interface_callbacks) OBSCOINKERNEL_ARG_NONNULL(1);

/**
 * Destroy the context options.
 */
OBSCOINKERNEL_API void obsck_context_options_destroy(obsck_ContextOptions* context_options);

///@}

/** @name Context
 * Functions for working with contexts.
 */
///@{

/**
 * @brief Create a new kernel context. If the options have not been previously
 * set, their corresponding fields will be initialized to default values; the
 * context will assume mainnet chain parameters and won't attempt to call the
 * kernel notification callbacks.
 *
 * @param[in] context_options Nullable, created by @ref obsck_context_options_create.
 * @return                    The allocated context, or null on error.
 */
OBSCOINKERNEL_API obsck_Context* OBSCOINKERNEL_WARN_UNUSED_RESULT obsck_context_create(
    const obsck_ContextOptions* context_options);

/**
 * Copy the context.
 */
OBSCOINKERNEL_API obsck_Context* OBSCOINKERNEL_WARN_UNUSED_RESULT obsck_context_copy(
    const obsck_Context* context) OBSCOINKERNEL_ARG_NONNULL(1);

/**
 * @brief Interrupt can be used to halt long-running validation functions like
 * when reindexing, importing or processing blocks.
 *
 * @param[in] context  Non-null.
 * @return             0 if the interrupt was successful, non-zero otherwise.
 */
OBSCOINKERNEL_API int OBSCOINKERNEL_WARN_UNUSED_RESULT obsck_context_interrupt(
    obsck_Context* context) OBSCOINKERNEL_ARG_NONNULL(1);

/**
 * Destroy the context.
 */
OBSCOINKERNEL_API void obsck_context_destroy(obsck_Context* context);

///@}

/** @name BlockTreeEntry
 * Functions for working with block tree entries.
 */
///@{

/**
 * @brief Returns the previous block tree entry in the tree, or null if the current
 * block tree entry is the genesis block.
 *
 * @param[in] block_tree_entry Non-null.
 * @return                     The previous block tree entry, or null on error or if the current block tree entry is the genesis block.
 */
OBSCOINKERNEL_API const obsck_BlockTreeEntry* obsck_block_tree_entry_get_previous(
    const obsck_BlockTreeEntry* block_tree_entry) OBSCOINKERNEL_ARG_NONNULL(1);

/**
 * @brief Return the obsck_BlockHeader associated with this entry.
 *
 * @param[in] block_tree_entry Non-null.
 * @return                     obsck_BlockHeader.
 */
OBSCOINKERNEL_API obsck_BlockHeader* OBSCOINKERNEL_WARN_UNUSED_RESULT obsck_block_tree_entry_get_block_header(
    const obsck_BlockTreeEntry* block_tree_entry) OBSCOINKERNEL_ARG_NONNULL(1);

/**
 * @brief Return the height of a certain block tree entry.
 *
 * @param[in] block_tree_entry Non-null.
 * @return                     The block height.
 */
OBSCOINKERNEL_API int32_t obsck_block_tree_entry_get_height(
    const obsck_BlockTreeEntry* block_tree_entry) OBSCOINKERNEL_ARG_NONNULL(1);

/**
 * @brief Return the block hash associated with a block tree entry.
 *
 * @param[in] block_tree_entry Non-null.
 * @return                     The block hash.
 */
OBSCOINKERNEL_API const obsck_BlockHash* obsck_block_tree_entry_get_block_hash(
    const obsck_BlockTreeEntry* block_tree_entry) OBSCOINKERNEL_ARG_NONNULL(1);

/**
 * @brief Check if two block tree entries are equal. Two block tree entries are equal when they
 * point to the same block.
 *
 * @param[in] entry1 Non-null.
 * @param[in] entry2 Non-null.
 * @return           1 if the block tree entries are equal, 0 otherwise.
 */
OBSCOINKERNEL_API int obsck_block_tree_entry_equals(
    const obsck_BlockTreeEntry* entry1, const obsck_BlockTreeEntry* entry2) OBSCOINKERNEL_ARG_NONNULL(1, 2);

/**
 * @brief Return the ancestor of a obsck_BlockTreeEntry at the given height.
 *
 * @param[in] block_tree_entry Non-null.
 * @param[in] height           The height of the requested ancestor.
 * @return                     The ancestor at the given height.
 */
OBSCOINKERNEL_API const obsck_BlockTreeEntry* obsck_block_tree_entry_get_ancestor(
    const obsck_BlockTreeEntry* block_tree_entry,
    int32_t height) OBSCOINKERNEL_ARG_NONNULL(1);

///@}

/** @name ChainstateManagerOptions
 * Functions for working with chainstate manager options.
 */
///@{

/**
 * @brief Create options for the chainstate manager.
 *
 * @param[in] context          Non-null, the created options and through it the chainstate manager will
 *                             associate with this kernel context for the duration of their lifetimes.
 * @param[in] data_directory   Path string of the directory containing the chainstate data. If the directory
 *                             does not exist yet, it will be created.
 * @param[in] blocks_directory Path string of the directory containing the block data. If the directory
 *                             does not exist yet, it will be created.
 * @return                     The allocated chainstate manager options, or null on error (e.g. if a path is invalid).
 */
OBSCOINKERNEL_API obsck_ChainstateManagerOptions* OBSCOINKERNEL_WARN_UNUSED_RESULT obsck_chainstate_manager_options_create(
    const obsck_Context* context,
    const char* data_directory,
    size_t data_directory_len,
    const char* blocks_directory,
    size_t blocks_directory_len) OBSCOINKERNEL_ARG_NONNULL(1);

/**
 * @brief Set the number of available worker threads used during validation.
 *
 * @param[in] chainstate_manager_options Non-null, options to be set.
 * @param[in] worker_threads             The number of worker threads that should be spawned in the thread pool
 *                                       used for validation. When set to 0 no parallel verification is done.
 *                                       The value range is clamped internally between 0 and 15.
 */
OBSCOINKERNEL_API void obsck_chainstate_manager_options_set_worker_threads_num(
    obsck_ChainstateManagerOptions* chainstate_manager_options,
    int worker_threads) OBSCOINKERNEL_ARG_NONNULL(1);

/**
 * @brief Set the total database cache used by the chainstate manager.
 *
 * The total cache is split internally between the block tree database,
 * chainstate database, and in-memory coins cache. If this function is not
 * called, the total cache defaults to 450 MiB.
 *
 * @param[in] chainstate_manager_options Non-null, options to be set.
 * @param[in] database_cache_bytes       The total database cache size in bytes. Values below 4 MiB are rejected.
 *                                       On 32-bit systems, values above 1 GiB are also rejected.
 * @return                               0 if the set was successful, non-zero if the set failed.
 */
OBSCOINKERNEL_API int OBSCOINKERNEL_WARN_UNUSED_RESULT obsck_chainstate_manager_options_set_database_cache_bytes(
    obsck_ChainstateManagerOptions* chainstate_manager_options,
    uint64_t database_cache_bytes) OBSCOINKERNEL_ARG_NONNULL(1);

/**
 * @brief Sets wipe db in the options. In combination with calling
 * @ref obsck_chainstate_manager_import_blocks this triggers either a full reindex,
 * or a reindex of just the chainstate database.
 *
 * @param[in] chainstate_manager_options Non-null, created by @ref obsck_chainstate_manager_options_create.
 * @param[in] wipe_block_tree_db         Set wipe block tree db. Should only be 1 if wipe_chainstate_db is 1 too.
 * @param[in] wipe_chainstate_db         Set wipe chainstate db.
 * @return                               0 if the set was successful, non-zero if the set failed.
 * @note                                 When a wipe is set, the caller must invoke @ref obsck_chainstate_manager_import_blocks
 *                                       on the resulting chainstate manager before using it for anything else.
 */
OBSCOINKERNEL_API int OBSCOINKERNEL_WARN_UNUSED_RESULT obsck_chainstate_manager_options_set_wipe_dbs(
    obsck_ChainstateManagerOptions* chainstate_manager_options,
    int wipe_block_tree_db,
    int wipe_chainstate_db) OBSCOINKERNEL_ARG_NONNULL(1);

/**
 * @brief Sets block tree db in memory in the options.
 *
 * @param[in] chainstate_manager_options   Non-null, created by @ref obsck_chainstate_manager_options_create.
 * @param[in] block_tree_db_in_memory      Set block tree db in memory.
 */
OBSCOINKERNEL_API void obsck_chainstate_manager_options_update_block_tree_db_in_memory(
    obsck_ChainstateManagerOptions* chainstate_manager_options,
    int block_tree_db_in_memory) OBSCOINKERNEL_ARG_NONNULL(1);

/**
 * @brief Sets chainstate db in memory in the options.
 *
 * @param[in] chainstate_manager_options Non-null, created by @ref obsck_chainstate_manager_options_create.
 * @param[in] chainstate_db_in_memory    Set chainstate db in memory.
 */
OBSCOINKERNEL_API void obsck_chainstate_manager_options_update_chainstate_db_in_memory(
    obsck_ChainstateManagerOptions* chainstate_manager_options,
    int chainstate_db_in_memory) OBSCOINKERNEL_ARG_NONNULL(1);

/**
 * Destroy the chainstate manager options.
 */
OBSCOINKERNEL_API void obsck_chainstate_manager_options_destroy(obsck_ChainstateManagerOptions* chainstate_manager_options);

///@}

/** @name ChainstateManager
 * Functions for chainstate management.
 */
///@{

/**
 * @brief Create a chainstate manager. This is the main object for many
 * validation tasks as well as for retrieving data from the chain and
 * interacting with its chainstate and indexes.
 *
 * @param[in] chainstate_manager_options Non-null, created by @ref obsck_chainstate_manager_options_create.
 * @return                               The allocated chainstate manager, or null on error.
 */
OBSCOINKERNEL_API obsck_ChainstateManager* OBSCOINKERNEL_WARN_UNUSED_RESULT obsck_chainstate_manager_create(
    const obsck_ChainstateManagerOptions* chainstate_manager_options) OBSCOINKERNEL_ARG_NONNULL(1);

/**
 * @brief Get the obsck_BlockTreeEntry whose associated obsck_BlockHeader has the most
 * known cumulative proof of work.
 *
 * @param[in] chainstate_manager Non-null.
 * @return                       The obsck_BlockTreeEntry, or null if no block headers have been loaded.
 */
OBSCOINKERNEL_API const obsck_BlockTreeEntry* obsck_chainstate_manager_get_best_entry(
    const obsck_ChainstateManager* chainstate_manager) OBSCOINKERNEL_ARG_NONNULL(1);

/**
 * @brief Processes and validates the provided obsck_BlockHeader.
 *
 * @param[in] chainstate_manager        Non-null.
 * @param[in] header                    Non-null obsck_BlockHeader to be validated.
 * @return                              The obsck_BlockValidationState containing validation result, or null on error.
 */
OBSCOINKERNEL_API obsck_BlockValidationState* OBSCOINKERNEL_WARN_UNUSED_RESULT obsck_chainstate_manager_process_block_header(
    obsck_ChainstateManager* chainstate_manager,
    const obsck_BlockHeader* header) OBSCOINKERNEL_ARG_NONNULL(1, 2);

/**
 * @brief Triggers the start of a reindex if the wipe options were previously
 * set for the chainstate manager. Can also import an array of existing block
 * files selected by the user.
 *
 * Do not call this while another obsck_chainstate_manager_import_blocks call
 * on the same chainstate manager is in progress. The process aborts when this
 * is detected.
 *
 * @param[in] chainstate_manager        Non-null.
 * @param[in] block_file_paths_data     Nullable, array of block files described by their full filesystem paths.
 * @param[in] block_file_paths_lens     Nullable, array containing the lengths of each of the paths.
 * @param[in] block_file_paths_data_len Length of the block_file_paths_data and block_file_paths_len arrays.
 * @return                              0 if the import blocks call was completed successfully, non-zero otherwise.
 */
OBSCOINKERNEL_API int OBSCOINKERNEL_WARN_UNUSED_RESULT obsck_chainstate_manager_import_blocks(
    obsck_ChainstateManager* chainstate_manager,
    const char** block_file_paths_data, size_t* block_file_paths_lens,
    size_t block_file_paths_data_len) OBSCOINKERNEL_ARG_NONNULL(1);

/**
 * @brief Process and validate the passed in block with the chainstate
 * manager. Processing first does checks on the block, and if these passed,
 * saves it to disk. It then validates the block against the utxo set. If it is
 * valid, the chain is extended with it. The return value is not indicative of
 * the block's validity. Detailed information on the validity of the block can
 * be retrieved by registering the `block_checked` callback in the validation
 * interface.
 *
 * @param[in] chainstate_manager Non-null.
 * @param[in] block              Non-null, block to be validated.
 *
 * @param[out] new_block         Nullable, will be set to 1 if this block was not processed before. Note that this means it
 *                               might also not be 1 if processing was attempted before, but the block was found invalid
 *                               before its data was persisted.
 * @return                       0 if processing the block was successful. Will also return 0 for valid, but duplicate blocks.
 */
OBSCOINKERNEL_API int OBSCOINKERNEL_WARN_UNUSED_RESULT obsck_chainstate_manager_process_block(
    obsck_ChainstateManager* chainstate_manager,
    const obsck_Block* block,
    int* new_block) OBSCOINKERNEL_ARG_NONNULL(1, 2, 3);

/**
 * @brief Returns the best known currently active chain. Its lifetime is
 * dependent on the chainstate manager. It can be thought of as a view on a
 * vector of block tree entries that form the best chain. The returned chain
 * reference always points to the currently active best chain. However, state
 * transitions within the chainstate manager (e.g., processing blocks) will
 * update the chain's contents. Data retrieved from this chain is only
 * consistent up to the point when new data is processed in the chainstate
 * manager. It is the user's responsibility to guard against these
 * inconsistencies.
 *
 * @param[in] chainstate_manager Non-null.
 * @return                       The chain.
 */
OBSCOINKERNEL_API const obsck_Chain* obsck_chainstate_manager_get_active_chain(
    const obsck_ChainstateManager* chainstate_manager) OBSCOINKERNEL_ARG_NONNULL(1);

/**
 * @brief Retrieve a block tree entry by its block hash.
 *
 * @param[in] chainstate_manager Non-null.
 * @param[in] block_hash         Non-null.
 * @return                       The block tree entry of the block with the passed in hash, or null if
 *                               the block hash is not found.
 */
OBSCOINKERNEL_API const obsck_BlockTreeEntry* obsck_chainstate_manager_get_block_tree_entry_by_hash(
    const obsck_ChainstateManager* chainstate_manager,
    const obsck_BlockHash* block_hash) OBSCOINKERNEL_ARG_NONNULL(1, 2);

/**
 * Destroy the chainstate manager.
 */
OBSCOINKERNEL_API void obsck_chainstate_manager_destroy(obsck_ChainstateManager* chainstate_manager);

///@}

/** @name Block
 * Functions for working with blocks.
 */
///@{

/**
 * @brief Reads the block the passed in block tree entry points to from disk and
 * returns it.
 *
 * @param[in] chainstate_manager Non-null.
 * @param[in] block_tree_entry   Non-null.
 * @return                       The read out block, or null on error.
 */
OBSCOINKERNEL_API obsck_Block* OBSCOINKERNEL_WARN_UNUSED_RESULT obsck_block_read(
    const obsck_ChainstateManager* chainstate_manager,
    const obsck_BlockTreeEntry* block_tree_entry) OBSCOINKERNEL_ARG_NONNULL(1, 2);

/**
 * @brief Parse a serialized raw block into a new block object.
 *
 * @param[in] raw_block     Serialized block.
 * @param[in] raw_block_len Length of the serialized block.
 * @return                  The allocated block, or null on error.
 */
OBSCOINKERNEL_API obsck_Block* OBSCOINKERNEL_WARN_UNUSED_RESULT obsck_block_create(
    const void* raw_block, size_t raw_block_len);

/**
 * @brief Copy a block. Blocks are reference counted, so this just increments
 * the reference count.
 *
 * @param[in] block Non-null.
 * @return          The copied block.
 */
OBSCOINKERNEL_API obsck_Block* OBSCOINKERNEL_WARN_UNUSED_RESULT obsck_block_copy(
    const obsck_Block* block) OBSCOINKERNEL_ARG_NONNULL(1);

/** Bitflags to control context-free block checks (optional). */
typedef uint32_t obsck_BlockCheckFlags;
#define obsck_BlockCheckFlags_BASE   ((obsck_BlockCheckFlags)0)                                                        //!< run the base context-free block checks only
#define obsck_BlockCheckFlags_POW    ((obsck_BlockCheckFlags)(1U << 0))                                                //!< run CheckProofOfWork via CheckBlockHeader
#define obsck_BlockCheckFlags_MERKLE ((obsck_BlockCheckFlags)(1U << 1))                                                //!< verify merkle root (and mutation detection)
#define obsck_BlockCheckFlags_ALL    ((obsck_BlockCheckFlags)(obsck_BlockCheckFlags_POW | obsck_BlockCheckFlags_MERKLE)) //!< enable all optional context-free block checks

/**
 * @brief Perform context-free validation checks on a obsck_Block.
 *
 * Runs the base context-free block checks (size limits, coinbase structure,
 * transaction checks, and sigop limits) using the supplied
 * obsck_ConsensusParams. The proof-of-work and merkle-root checks are optional
 * and can be toggled via @p flags. Note that this does not include any
 * transaction script, timestamps, order, or other checks that may require more
 * context.
 *
 * @param[in]     block             Non-null, obsck_Block to validate.
 * @param[in]     consensus_params  Non-null, obsck_ConsensusParams for validation.
 * @param[in]     flags             Bitmask of obsck_BlockCheckFlags controlling the
 *                                  optional POW and merkle-root checks. Use
 *                                  obsck_BlockCheckFlags_BASE to run only the base
 *                                  checks.
 * @param[out]    validation_state  Non-null, previously created with
 *                                  obsck_block_validation_state_create.
 *                                  Overwritten in-place with the validation
 *                                  result.
 * @return                          1 if the obsck_Block passed the checks, 0 otherwise.
 */
OBSCOINKERNEL_API int obsck_block_check(
    const obsck_Block* block,
    const obsck_ConsensusParams* consensus_params,
    obsck_BlockCheckFlags flags,
    obsck_BlockValidationState* validation_state) OBSCOINKERNEL_ARG_NONNULL(1, 2, 4);

/**
 * @brief Count the number of transactions contained in a block.
 *
 * @param[in] block Non-null.
 * @return          The number of transactions in the block.
 */
OBSCOINKERNEL_API size_t obsck_block_count_transactions(
    const obsck_Block* block) OBSCOINKERNEL_ARG_NONNULL(1);

/**
 * @brief Get the transaction at the provided index. The returned transaction
 * is not owned and depends on the lifetime of the block.
 *
 * @param[in] block             Non-null.
 * @param[in] transaction_index The index of the transaction to be retrieved.
 * @return                      The transaction.
 */
OBSCOINKERNEL_API const obsck_Transaction* obsck_block_get_transaction_at(
    const obsck_Block* block, size_t transaction_index) OBSCOINKERNEL_ARG_NONNULL(1);

/**
 * @brief Get the obsck_BlockHeader from the block.
 *
 * Creates a new obsck_BlockHeader object from the block's header data.
 *
 * @param[in] block Non-null obsck_Block
 * @return          obsck_BlockHeader.
 */
OBSCOINKERNEL_API obsck_BlockHeader* OBSCOINKERNEL_WARN_UNUSED_RESULT obsck_block_get_header(
    const obsck_Block* block) OBSCOINKERNEL_ARG_NONNULL(1);

/**
 * @brief Calculate and return the hash of a block.
 *
 * @param[in] block Non-null.
 * @return    The block hash.
 */
OBSCOINKERNEL_API obsck_BlockHash* OBSCOINKERNEL_WARN_UNUSED_RESULT obsck_block_get_hash(
    const obsck_Block* block) OBSCOINKERNEL_ARG_NONNULL(1);

/**
 * @brief Serializes the block through the passed in callback to bytes.
 * This is consensus serialization that is also used for the P2P network.
 *
 * @param[in] block     Non-null.
 * @param[in] writer    Non-null, callback to a write bytes function.
 * @param[in] user_data Holds a user-defined opaque structure that will be
 *                      passed back through the writer callback.
 * @return              0 on success.
 */
OBSCOINKERNEL_API int OBSCOINKERNEL_WARN_UNUSED_RESULT obsck_block_to_bytes(
    const obsck_Block* block,
    obsck_WriteBytes writer,
    void* user_data) OBSCOINKERNEL_ARG_NONNULL(1, 2);

/**
 * Destroy the block.
 */
OBSCOINKERNEL_API void obsck_block_destroy(obsck_Block* block);

///@}

/** @name BlockValidationState
 * Functions for working with block validation states.
 */
///@{

/**
 * Create a new obsck_BlockValidationState.
 */
OBSCOINKERNEL_API obsck_BlockValidationState* OBSCOINKERNEL_WARN_UNUSED_RESULT obsck_block_validation_state_create();

/**
 * Returns the validation mode from an opaque obsck_BlockValidationState pointer.
 */
OBSCOINKERNEL_API obsck_ValidationMode obsck_block_validation_state_get_validation_mode(
    const obsck_BlockValidationState* block_validation_state) OBSCOINKERNEL_ARG_NONNULL(1);

/**
 * Returns the validation result from an opaque obsck_BlockValidationState pointer.
 */
OBSCOINKERNEL_API obsck_BlockValidationResult obsck_block_validation_state_get_block_validation_result(
    const obsck_BlockValidationState* block_validation_state) OBSCOINKERNEL_ARG_NONNULL(1);

/**
 * @brief Copies the obsck_BlockValidationState.
 *
 * @param[in] block_validation_state Non-null.
 * @return                           The copied obsck_BlockValidationState.
 */
OBSCOINKERNEL_API obsck_BlockValidationState* OBSCOINKERNEL_WARN_UNUSED_RESULT obsck_block_validation_state_copy(
    const obsck_BlockValidationState* block_validation_state) OBSCOINKERNEL_ARG_NONNULL(1);

/**
 * Destroy the obsck_BlockValidationState.
 */
OBSCOINKERNEL_API void obsck_block_validation_state_destroy(
    obsck_BlockValidationState* block_validation_state);

///@}

/** @name Chain
 * Functions for working with the chain
 */
///@{

/**
 * @brief Return the height of the tip of the chain.
 *
 * @param[in] chain Non-null.
 * @return          The current height.
 */
OBSCOINKERNEL_API int32_t obsck_chain_get_height(
    const obsck_Chain* chain) OBSCOINKERNEL_ARG_NONNULL(1);

/**
 * @brief Retrieve a block tree entry by its height in the currently active chain.
 * Once retrieved there is no guarantee that it remains in the active chain.
 *
 * @param[in] chain        Non-null.
 * @param[in] block_height Height in the chain of the to be retrieved block tree entry.
 * @return                 The block tree entry at a certain height in the currently active chain, or null
 *                         if the height is out of bounds.
 */
OBSCOINKERNEL_API const obsck_BlockTreeEntry* obsck_chain_get_by_height(
    const obsck_Chain* chain,
    int32_t block_height) OBSCOINKERNEL_ARG_NONNULL(1);

/**
 * @brief Return true if the passed in chain contains the block tree entry.
 *
 * @param[in] chain            Non-null.
 * @param[in] block_tree_entry Non-null.
 * @return                     1 if the block_tree_entry is in the chain, 0 otherwise.
 *
 */
OBSCOINKERNEL_API int obsck_chain_contains(
    const obsck_Chain* chain,
    const obsck_BlockTreeEntry* block_tree_entry) OBSCOINKERNEL_ARG_NONNULL(1, 2);

///@}

/** @name BlockSpentOutputs
 * Functions for working with block spent outputs.
 */
///@{

/**
 * @brief Reads the block spent coins data the passed in block tree entry points to from
 * disk and returns it.
 *
 * @param[in] chainstate_manager Non-null.
 * @param[in] block_tree_entry   Non-null.
 * @return                       The read out block spent outputs, or null on error.
 */
OBSCOINKERNEL_API obsck_BlockSpentOutputs* OBSCOINKERNEL_WARN_UNUSED_RESULT obsck_block_spent_outputs_read(
    const obsck_ChainstateManager* chainstate_manager,
    const obsck_BlockTreeEntry* block_tree_entry) OBSCOINKERNEL_ARG_NONNULL(1, 2);

/**
 * @brief Copy a block's spent outputs.
 *
 * @param[in] block_spent_outputs Non-null.
 * @return                        The copied block spent outputs.
 */
OBSCOINKERNEL_API obsck_BlockSpentOutputs* OBSCOINKERNEL_WARN_UNUSED_RESULT obsck_block_spent_outputs_copy(
    const obsck_BlockSpentOutputs* block_spent_outputs) OBSCOINKERNEL_ARG_NONNULL(1);

/**
 * @brief Returns the number of transaction spent outputs whose data is contained in
 * block spent outputs.
 *
 * @param[in] block_spent_outputs Non-null.
 * @return                        The number of transaction spent outputs data in the block spent outputs.
 */
OBSCOINKERNEL_API size_t obsck_block_spent_outputs_count(
    const obsck_BlockSpentOutputs* block_spent_outputs) OBSCOINKERNEL_ARG_NONNULL(1);

/**
 * @brief Returns a transaction spent outputs contained in the block spent
 * outputs at a certain index. The returned pointer is unowned and only valid
 * for the lifetime of block_spent_outputs.
 *
 * @param[in] block_spent_outputs             Non-null.
 * @param[in] transaction_spent_outputs_index The index of the transaction spent outputs within the block spent outputs.
 * @return                                    A transaction spent outputs pointer.
 */
OBSCOINKERNEL_API const obsck_TransactionSpentOutputs* obsck_block_spent_outputs_get_transaction_spent_outputs_at(
    const obsck_BlockSpentOutputs* block_spent_outputs,
    size_t transaction_spent_outputs_index) OBSCOINKERNEL_ARG_NONNULL(1);

/**
 * Destroy the block spent outputs.
 */
OBSCOINKERNEL_API void obsck_block_spent_outputs_destroy(obsck_BlockSpentOutputs* block_spent_outputs);

///@}

/** @name TransactionSpentOutputs
 * Functions for working with the spent coins of a transaction
 */
///@{

/**
 * @brief Copy a transaction's spent outputs.
 *
 * @param[in] transaction_spent_outputs Non-null.
 * @return                              The copied transaction spent outputs.
 */
OBSCOINKERNEL_API obsck_TransactionSpentOutputs* OBSCOINKERNEL_WARN_UNUSED_RESULT obsck_transaction_spent_outputs_copy(
    const obsck_TransactionSpentOutputs* transaction_spent_outputs) OBSCOINKERNEL_ARG_NONNULL(1);

/**
 * @brief Returns the number of previous transaction outputs contained in the
 * transaction spent outputs data.
 *
 * @param[in] transaction_spent_outputs Non-null
 * @return                              The number of spent transaction outputs for the transaction.
 */
OBSCOINKERNEL_API size_t obsck_transaction_spent_outputs_count(
    const obsck_TransactionSpentOutputs* transaction_spent_outputs) OBSCOINKERNEL_ARG_NONNULL(1);

/**
 * @brief Returns a coin contained in the transaction spent outputs at a
 * certain index. The returned pointer is unowned and only valid for the
 * lifetime of transaction_spent_outputs.
 *
 * @param[in] transaction_spent_outputs Non-null.
 * @param[in] coin_index                The index of the to be retrieved coin within the
 *                                      transaction spent outputs.
 * @return                              A coin pointer.
 */
OBSCOINKERNEL_API const obsck_Coin* obsck_transaction_spent_outputs_get_coin_at(
    const obsck_TransactionSpentOutputs* transaction_spent_outputs,
    size_t coin_index) OBSCOINKERNEL_ARG_NONNULL(1);

/**
 * Destroy the transaction spent outputs.
 */
OBSCOINKERNEL_API void obsck_transaction_spent_outputs_destroy(obsck_TransactionSpentOutputs* transaction_spent_outputs);

///@}

/** @name Transaction Input
 * Functions for working with transaction inputs.
 */
///@{

/**
 * @brief Copy a transaction input.
 *
 * @param[in] transaction_input Non-null.
 * @return                      The copied transaction input.
 */
OBSCOINKERNEL_API obsck_TransactionInput* OBSCOINKERNEL_WARN_UNUSED_RESULT obsck_transaction_input_copy(
    const obsck_TransactionInput* transaction_input) OBSCOINKERNEL_ARG_NONNULL(1);

/**
 * @brief Get the transaction out point. The returned transaction out point is
 * not owned and depends on the lifetime of the transaction.
 *
 * @param[in] transaction_input Non-null.
 * @return                      The transaction out point.
 */
OBSCOINKERNEL_API const obsck_TransactionOutPoint* obsck_transaction_input_get_out_point(
    const obsck_TransactionInput* transaction_input) OBSCOINKERNEL_ARG_NONNULL(1);

/**
 * @brief Get a transaction input's nSequence value.
 *
 * @param[in] transaction_input Non-null.
 * @return                      The nSequence value.
 */
OBSCOINKERNEL_API uint32_t obsck_transaction_input_get_sequence(
    const obsck_TransactionInput* transaction_input) OBSCOINKERNEL_ARG_NONNULL(1);

/**
 * @brief Get the witness stack of a transaction input. The returned witness
 * stack is not owned and depends on the lifetime of the transaction input.
 *
 * @param[in] transaction_input Non-null.
 * @return                      The witness stack.
 */
OBSCOINKERNEL_API const obsck_WitnessStack* obsck_transaction_input_get_witness_stack(
    const obsck_TransactionInput* transaction_input) OBSCOINKERNEL_ARG_NONNULL(1);

/**
 * @brief Serialize the script sig of a transaction input through the passed
 * in callback.
 *
 * @param[in] transaction_input Non-null.
 * @param[in] writer            Non-null, function pointer for writing bytes.
 * @param[in] user_data         Nullable, passed back through the writer callback.
 * @return                      The return value of the writer.
 */
OBSCOINKERNEL_API int OBSCOINKERNEL_WARN_UNUSED_RESULT obsck_transaction_input_get_script_sig(
    const obsck_TransactionInput* transaction_input,
    obsck_WriteBytes writer,
    void* user_data) OBSCOINKERNEL_ARG_NONNULL(1, 2);

/**
 * Destroy the transaction input.
 */
OBSCOINKERNEL_API void obsck_transaction_input_destroy(obsck_TransactionInput* transaction_input);

///@}

/** @name Witness Stack
 * Functions for working with witness stacks.
 */
///@{

/**
 * @brief Return the number of items in a witness stack.
 *
 * @param[in] witness_stack Non-null.
 * @return                  The number of witness stack items.
 */
OBSCOINKERNEL_API size_t obsck_witness_stack_count_items(
    const obsck_WitnessStack* witness_stack) OBSCOINKERNEL_ARG_NONNULL(1);

/**
 * @brief Serialize a witness stack item at a given index through the passed in
 * callback.
 *
 * @param[in] witness_stack Non-null.
 * @param[in] index         Index of the item in the witness stack.
 * @param[in] writer        Non-null, function pointer for writing bytes.
 * @param[in] user_data     Nullable, passed back through the writer callback.
 * @return                  The return value of the writer.
 * @pre                    index < obsck_witness_stack_count_items(witness_stack)
 */
OBSCOINKERNEL_API int OBSCOINKERNEL_WARN_UNUSED_RESULT obsck_witness_stack_get_item_at(
    const obsck_WitnessStack* witness_stack,
    size_t index,
    obsck_WriteBytes writer,
    void* user_data) OBSCOINKERNEL_ARG_NONNULL(1, 3);

/**
 * @brief Copy a witness stack.
 *
 * @param[in] witness_stack Non-null.
 * @return                  The copied witness stack.
 */
OBSCOINKERNEL_API obsck_WitnessStack* OBSCOINKERNEL_WARN_UNUSED_RESULT obsck_witness_stack_copy(
    const obsck_WitnessStack* witness_stack) OBSCOINKERNEL_ARG_NONNULL(1);

/**
 * Destroy the witness stack.
 */
OBSCOINKERNEL_API void obsck_witness_stack_destroy(obsck_WitnessStack* witness_stack);

///@}

/** @name Transaction Out Point
 * Functions for working with transaction out points.
 */
///@{

/**
 * @brief Copy a transaction out point.
 *
 * @param[in] transaction_out_point Non-null.
 * @return                          The copied transaction out point.
 */
OBSCOINKERNEL_API obsck_TransactionOutPoint* OBSCOINKERNEL_WARN_UNUSED_RESULT obsck_transaction_out_point_copy(
    const obsck_TransactionOutPoint* transaction_out_point) OBSCOINKERNEL_ARG_NONNULL(1);

/**
 * @brief Get the output position from the transaction out point.
 *
 * @param[in] transaction_out_point Non-null.
 * @return                          The output index.
 */
OBSCOINKERNEL_API uint32_t obsck_transaction_out_point_get_index(
    const obsck_TransactionOutPoint* transaction_out_point) OBSCOINKERNEL_ARG_NONNULL(1);

/**
 * @brief Get the txid from the transaction out point. The returned txid is
 * not owned and depends on the lifetime of the transaction out point.
 *
 * @param[in] transaction_out_point Non-null.
 * @return                          The txid.
 */
OBSCOINKERNEL_API const obsck_Txid* obsck_transaction_out_point_get_txid(
    const obsck_TransactionOutPoint* transaction_out_point) OBSCOINKERNEL_ARG_NONNULL(1);

/**
 * Destroy the transaction out point.
 */
OBSCOINKERNEL_API void obsck_transaction_out_point_destroy(obsck_TransactionOutPoint* transaction_out_point);

///@}

/** @name Txid
 * Functions for working with txids.
 */
///@{

/**
 * @brief Copy a txid.
 *
 * @param[in] txid Non-null.
 * @return         The copied txid.
 */
OBSCOINKERNEL_API obsck_Txid* OBSCOINKERNEL_WARN_UNUSED_RESULT obsck_txid_copy(
    const obsck_Txid* txid) OBSCOINKERNEL_ARG_NONNULL(1);

/**
 * @brief Check if two txids are equal.
 *
 * @param[in] txid1 Non-null.
 * @param[in] txid2 Non-null.
 * @return          0 if the txid is not equal.
 */
OBSCOINKERNEL_API int obsck_txid_equals(
    const obsck_Txid* txid1, const obsck_Txid* txid2) OBSCOINKERNEL_ARG_NONNULL(1, 2);

/**
 * @brief Serializes the txid to bytes.
 *
 * @param[in] txid    Non-null.
 * @param[out] output The serialized txid.
 */
OBSCOINKERNEL_API void obsck_txid_to_bytes(
    const obsck_Txid* txid, unsigned char output[32]) OBSCOINKERNEL_ARG_NONNULL(1, 2);

/**
 * Destroy the txid.
 */
OBSCOINKERNEL_API void obsck_txid_destroy(obsck_Txid* txid);

///@}

/** @name Wtxid
 * Functions for working with wtxids.
 */
///@{

/**
 * @brief Copy a wtxid.
 *
 * @param[in] wtxid Non-null.
 * @return          The copied wtxid.
 */
OBSCOINKERNEL_API obsck_Wtxid* OBSCOINKERNEL_WARN_UNUSED_RESULT obsck_wtxid_copy(
    const obsck_Wtxid* wtxid) OBSCOINKERNEL_ARG_NONNULL(1);

/**
 * @brief Check if two wtxids are equal.
 *
 * @param[in] wtxid1 Non-null.
 * @param[in] wtxid2 Non-null.
 * @return           0 if the wtxid is not equal.
 */
OBSCOINKERNEL_API int obsck_wtxid_equals(
    const obsck_Wtxid* wtxid1, const obsck_Wtxid* wtxid2) OBSCOINKERNEL_ARG_NONNULL(1, 2);

/**
 * @brief Serializes the wtxid to bytes.
 *
 * @param[in] wtxid    Non-null.
 * @param[out] output  The serialized wtxid.
 */
OBSCOINKERNEL_API void obsck_wtxid_to_bytes(
    const obsck_Wtxid* wtxid, unsigned char output[32]) OBSCOINKERNEL_ARG_NONNULL(1, 2);

/**
 * Destroy the wtxid.
 */
OBSCOINKERNEL_API void obsck_wtxid_destroy(obsck_Wtxid* wtxid);

///@}

/** @name Coin
 * Functions for working with coins.
 */
///@{

/**
 * @brief Copy a coin.
 *
 * @param[in] coin Non-null.
 * @return         The copied coin.
 */
OBSCOINKERNEL_API obsck_Coin* OBSCOINKERNEL_WARN_UNUSED_RESULT obsck_coin_copy(
    const obsck_Coin* coin) OBSCOINKERNEL_ARG_NONNULL(1);

/**
 * @brief Returns the block height where the transaction that
 * created this coin was included in.
 *
 * @param[in] coin Non-null.
 * @return         The block height of the coin.
 */
OBSCOINKERNEL_API uint32_t obsck_coin_confirmation_height(
    const obsck_Coin* coin) OBSCOINKERNEL_ARG_NONNULL(1);

/**
 * @brief Returns whether the containing transaction was a coinbase.
 *
 * @param[in] coin Non-null.
 * @return         1 if the coin is a coinbase coin, 0 otherwise.
 */
OBSCOINKERNEL_API int obsck_coin_is_coinbase(
    const obsck_Coin* coin) OBSCOINKERNEL_ARG_NONNULL(1);

/**
 * @brief Return the transaction output of a coin. The returned pointer is
 * unowned and only valid for the lifetime of the coin.
 *
 * @param[in] coin Non-null.
 * @return         A transaction output pointer.
 */
OBSCOINKERNEL_API const obsck_TransactionOutput* obsck_coin_get_output(
    const obsck_Coin* coin) OBSCOINKERNEL_ARG_NONNULL(1);

/**
 * Destroy the coin.
 */
OBSCOINKERNEL_API void obsck_coin_destroy(obsck_Coin* coin);

///@}

/** @name BlockHash
 * Functions for working with block hashes.
 */
///@{

/**
 * @brief Create a block hash from its raw data.
 */
OBSCOINKERNEL_API obsck_BlockHash* OBSCOINKERNEL_WARN_UNUSED_RESULT obsck_block_hash_create(
    const unsigned char block_hash[32]) OBSCOINKERNEL_ARG_NONNULL(1);

/**
 * @brief Check if two block hashes are equal.
 *
 * @param[in] hash1 Non-null.
 * @param[in] hash2 Non-null.
 * @return          0 if the block hashes are not equal.
 */
OBSCOINKERNEL_API int obsck_block_hash_equals(
    const obsck_BlockHash* hash1, const obsck_BlockHash* hash2) OBSCOINKERNEL_ARG_NONNULL(1, 2);

/**
 * @brief Copy a block hash.
 *
 * @param[in] block_hash Non-null.
 * @return               The copied block hash.
 */
OBSCOINKERNEL_API obsck_BlockHash* OBSCOINKERNEL_WARN_UNUSED_RESULT obsck_block_hash_copy(
    const obsck_BlockHash* block_hash) OBSCOINKERNEL_ARG_NONNULL(1);

/**
 * @brief Serializes the block hash to bytes.
 *
 * @param[in] block_hash     Non-null.
 * @param[out] output        The serialized block hash.
 */
OBSCOINKERNEL_API void obsck_block_hash_to_bytes(
    const obsck_BlockHash* block_hash, unsigned char output[32]) OBSCOINKERNEL_ARG_NONNULL(1, 2);

/**
 * Destroy the block hash.
 */
OBSCOINKERNEL_API void obsck_block_hash_destroy(obsck_BlockHash* block_hash);

///@}

/**
 * @name Block Header
 * Functions for working with block headers.
 */
///@{

/**
 * @brief Create a obsck_BlockHeader from serialized data.
 *
 * @param[in] raw_block_header      Non-null, serialized header data (80 bytes)
 * @param[in] raw_block_header_len  Length of serialized header (must be 80)
 * @return                          obsck_BlockHeader, or null on error.
 */
OBSCOINKERNEL_API obsck_BlockHeader* OBSCOINKERNEL_WARN_UNUSED_RESULT obsck_block_header_create(
    const void* raw_block_header, size_t raw_block_header_len) OBSCOINKERNEL_ARG_NONNULL(1);

/**
 * @brief Copy a obsck_BlockHeader.
 *
 * @param[in] header    Non-null obsck_BlockHeader.
 * @return              Copied obsck_BlockHeader.
 */
OBSCOINKERNEL_API obsck_BlockHeader* OBSCOINKERNEL_WARN_UNUSED_RESULT obsck_block_header_copy(
    const obsck_BlockHeader* header) OBSCOINKERNEL_ARG_NONNULL(1);

/**
 * @brief Get the obsck_BlockHash.
 *
 * @param[in] header    Non-null header
 * @return              obsck_BlockHash.
 */
OBSCOINKERNEL_API obsck_BlockHash* OBSCOINKERNEL_WARN_UNUSED_RESULT obsck_block_header_get_hash(
    const obsck_BlockHeader* header) OBSCOINKERNEL_ARG_NONNULL(1);

/**
 * @brief Get the previous obsck_BlockHash from obsck_BlockHeader. The returned hash
 * is unowned and only valid for the lifetime of the obsck_BlockHeader.
 *
 * @param[in] header    Non-null obsck_BlockHeader
 * @return              Previous obsck_BlockHash
 */
OBSCOINKERNEL_API const obsck_BlockHash* obsck_block_header_get_prev_hash(
    const obsck_BlockHeader* header) OBSCOINKERNEL_ARG_NONNULL(1);

/**
 * @brief Get the Merkle root from obsck_BlockHeader.
 *
 * @param[in] header Non-null obsck_BlockHeader.
 * @param[out] output The 32-byte Merkle root.
 */
OBSCOINKERNEL_API void obsck_block_header_get_merkle_root(
    const obsck_BlockHeader* header, unsigned char output[32]) OBSCOINKERNEL_ARG_NONNULL(1, 2);

/**
 * @brief Get the timestamp from obsck_BlockHeader.
 *
 * @param[in] header    Non-null obsck_BlockHeader
 * @return              Block timestamp (Unix epoch seconds)
 */
OBSCOINKERNEL_API uint32_t obsck_block_header_get_timestamp(
    const obsck_BlockHeader* header) OBSCOINKERNEL_ARG_NONNULL(1);

/**
 * @brief Get the nBits difficulty target from obsck_BlockHeader.
 *
 * @param[in] header    Non-null obsck_BlockHeader
 * @return              Difficulty target (compact format)
 */
OBSCOINKERNEL_API uint32_t obsck_block_header_get_bits(
    const obsck_BlockHeader* header) OBSCOINKERNEL_ARG_NONNULL(1);

/**
 * @brief Get the version from obsck_BlockHeader.
 *
 * @param[in] header    Non-null obsck_BlockHeader
 * @return              Block version
 */
OBSCOINKERNEL_API int32_t obsck_block_header_get_version(
    const obsck_BlockHeader* header) OBSCOINKERNEL_ARG_NONNULL(1);

/**
 * @brief Get the nonce from obsck_BlockHeader.
 *
 * @param[in] header    Non-null obsck_BlockHeader
 * @return              Nonce
 */
OBSCOINKERNEL_API uint32_t obsck_block_header_get_nonce(
    const obsck_BlockHeader* header) OBSCOINKERNEL_ARG_NONNULL(1);

/**
 * @brief Serializes the obsck_BlockHeader to bytes.
 * This is consensus serialization that is also used for the P2P network.
 *
 * @param[in] header    Non-null.
 * @param[out] output   The serialized block header (80 bytes).
 * @return              0 on success.
 */
OBSCOINKERNEL_API int OBSCOINKERNEL_WARN_UNUSED_RESULT obsck_block_header_to_bytes(
    const obsck_BlockHeader* header, unsigned char output[80]) OBSCOINKERNEL_ARG_NONNULL(1, 2);

/**
 * Destroy the obsck_BlockHeader.
 */
OBSCOINKERNEL_API void obsck_block_header_destroy(obsck_BlockHeader* header);

///@}

/** @name Testing
 * Functions intended for testing purposes only.
 */
///@{

/**
 * @brief Override the current time with a fixed timestamp for testing.
 *
 * Affects all kernel time reads globally. The caller is responsible
 * for gating usage (e.g. restricting to regtest) if desired.
 *
 * The upper bound (4294967295) matches the maximum value of a block header
 * timestamp.
 *
 * @param[in] timestamp Unix epoch seconds, or 0 to restore the system clock.
 * @return              0 on success, non-zero if timestamp is outside the
 *                      valid [0, 4294967295] range.
 */
OBSCOINKERNEL_API int OBSCOINKERNEL_WARN_UNUSED_RESULT obsck_set_mock_time(int64_t timestamp);

///@}

#ifdef __cplusplus
} // extern "C"
#endif // __cplusplus

#endif // OBSCOIN_KERNEL_OBSCOINKERNEL_H
