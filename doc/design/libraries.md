# Libraries

| Name                     | Description |
|--------------------------|-------------|
| *libobscoin_cli*         | RPC client functionality used by *obscoin-cli* executable |
| *libobscoin_common*      | Home for common functionality shared by different executables and libraries. Similar to *libobscoin_util*, but higher-level (see [Dependencies](#dependencies)). |
| *libobscoin_consensus*   | Consensus functionality used by *libobscoin_node* and *libobscoin_wallet*. |
| *libobscoin_crypto*      | Hardware-optimized functions for data encryption, hashing, message authentication, and key derivation. |
| *libobscoin_kernel*      | Consensus engine and support library used for validation by *libobscoin_node*. |
| *libobscoinqt*           | GUI functionality used by *obscoin-qt* and *obscoin-gui* executables. |
| *libobscoin_ipc*         | IPC functionality used by *obscoin-node* and *obscoin-gui* executables to communicate when [`-DENABLE_IPC=ON`](multiprocess.md) is used. |
| *libobscoin_node*        | P2P and RPC server functionality used by *obscoind* and *obscoin-qt* executables. |
| *libobscoin_util*        | Home for common functionality shared by different executables and libraries. Similar to *libobscoin_common*, but lower-level (see [Dependencies](#dependencies)). |
| *libobscoin_wallet*      | Wallet functionality used by *obscoind* and *obscoin-wallet* executables. |
| *libobscoin_wallet_tool* | Lower-level wallet functionality used by *obscoin-wallet* executable. |
| *libobscoin_zmq*         | [ZeroMQ](../zmq.md) functionality used by *obscoind* and *obscoin-qt* executables. |

## Conventions

- Most libraries are internal libraries and have APIs which are completely unstable! There are few or no restrictions on backwards compatibility or rules about external dependencies. An exception is *libobscoin_kernel*, which, at some future point, will have a documented external interface.

- Generally each library should have a corresponding source directory and namespace. Source code organization is a work in progress, so it is true that some namespaces are applied inconsistently, and if you look at [`add_library(obscoin_* ...)`](../../src/CMakeLists.txt) lists you can see that many libraries pull in files from outside their source directory. But when working with libraries, it is good to follow a consistent pattern like:

  - *libobscoin_node* code lives in `src/node/` in the `node::` namespace
  - *libobscoin_wallet* code lives in `src/wallet/` in the `wallet::` namespace
  - *libobscoin_ipc* code lives in `src/ipc/` in the `ipc::` namespace
  - *libobscoin_util* code lives in `src/util/` in the `util::` namespace
  - *libobscoin_consensus* code lives in `src/consensus/` in the `Consensus::` namespace

## Dependencies

- Libraries should minimize what other libraries they depend on, and only reference symbols following the arrows shown in the dependency graph below:

<table><tr><td>

```mermaid

%%{ init : { "flowchart" : { "curve" : "basis" }}}%%

graph TD;

obscoin-cli[obscoin-cli]-->libobscoin_cli;

obscoind[obscoind]-->libobscoin_node;
obscoind[obscoind]-->libobscoin_wallet;

obscoin-qt[obscoin-qt]-->libobscoin_node;
obscoin-qt[obscoin-qt]-->libobscoinqt;
obscoin-qt[obscoin-qt]-->libobscoin_wallet;

obscoin-wallet[obscoin-wallet]-->libobscoin_wallet;
obscoin-wallet[obscoin-wallet]-->libobscoin_wallet_tool;

libobscoin_cli-->libobscoin_util;
libobscoin_cli-->libobscoin_common;

libobscoin_consensus-->libobscoin_crypto;

libobscoin_common-->libobscoin_consensus;
libobscoin_common-->libobscoin_crypto;
libobscoin_common-->libobscoin_util;

libobscoin_kernel-->libobscoin_consensus;
libobscoin_kernel-->libobscoin_crypto;
libobscoin_kernel-->libobscoin_util;

libobscoin_node-->libobscoin_consensus;
libobscoin_node-->libobscoin_crypto;
libobscoin_node-->libobscoin_kernel;
libobscoin_node-->libobscoin_common;
libobscoin_node-->libobscoin_util;

libobscoinqt-->libobscoin_common;
libobscoinqt-->libobscoin_util;

libobscoin_util-->libobscoin_crypto;

libobscoin_wallet-->libobscoin_common;
libobscoin_wallet-->libobscoin_crypto;
libobscoin_wallet-->libobscoin_util;

libobscoin_wallet_tool-->libobscoin_wallet;
libobscoin_wallet_tool-->libobscoin_util;

classDef bold stroke-width:2px, font-weight:bold, font-size: smaller;
class obscoin-qt,obscoind,obscoin-cli,obscoin-wallet bold
```
</td></tr><tr><td>

**Dependency graph**. Arrows show linker symbol dependencies. *Crypto* lib depends on nothing. *Util* lib is depended on by everything. *Kernel* lib depends only on consensus, crypto, and util.

</td></tr></table>

- The graph shows what _linker symbols_ (functions and variables) from each library other libraries can call and reference directly, but it is not a call graph. For example, there is no arrow connecting *libobscoin_wallet* and *libobscoin_node* libraries, because these libraries are intended to be modular and not depend on each other's internal implementation details. But wallet code is still able to call node code indirectly through the `interfaces::Chain` abstract class in [`interfaces/chain.h`](../../src/interfaces/chain.h) and node code calls wallet code through the `interfaces::ChainClient` and `interfaces::Chain::Notifications` abstract classes in the same file. In general, defining abstract classes in [`src/interfaces/`](../../src/interfaces/) can be a convenient way of avoiding unwanted direct dependencies or circular dependencies between libraries.

- *libobscoin_crypto* should be a standalone dependency that any library can depend on, and it should not depend on any other libraries itself.

- *libobscoin_consensus* should only depend on *libobscoin_crypto*, and all other libraries besides *libobscoin_crypto* should be allowed to depend on it.

- *libobscoin_util* should be a standalone dependency that any library can depend on, and it should not depend on other libraries except *libobscoin_crypto*. It provides basic utilities that fill in gaps in the C++ standard library and provide lightweight abstractions over platform-specific features. Since the util library is distributed with the kernel and is usable by kernel applications, it shouldn't contain functions that external code shouldn't call, like higher level code targeted at the node or wallet. (*libobscoin_common* is a better place for higher level code, or code that is meant to be used by internal applications only.)

- *libobscoin_common* is a home for miscellaneous shared code used by different Obsidian Seal Coin applications. It should not depend on anything other than *libobscoin_util*, *libobscoin_consensus*, and *libobscoin_crypto*.

- *libobscoin_kernel* should only depend on *libobscoin_util*, *libobscoin_consensus*, and *libobscoin_crypto*.

- The only thing that should depend on *libobscoin_kernel* internally should be *libobscoin_node*. GUI and wallet libraries *libobscoinqt* and *libobscoin_wallet* in particular should not depend on *libobscoin_kernel* and the unneeded functionality it would pull in, like block validation. To the extent that GUI and wallet code need scripting and signing functionality, they should be able to get it from *libobscoin_consensus*, *libobscoin_common*, *libobscoin_crypto*, and *libobscoin_util*, instead of *libobscoin_kernel*.

- GUI, node, and wallet code internal implementations should all be independent of each other, and the *libobscoinqt*, *libobscoin_node*, *libobscoin_wallet* libraries should never reference each other's symbols. They should only call each other through [`src/interfaces/`](../../src/interfaces/) abstract interfaces.

## Work in progress

- Validation code is moving from *libobscoin_node* to *libobscoin_kernel* as part of [The libobscoinkernel Project #27587](https://github.com/obscoin/obscoin/issues/27587)
