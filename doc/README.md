Obsidian Seal Coin
=============

Setup
---------------------
Obsidian Seal Coin is the original Obsidian Seal Coin client and it builds the backbone of the network. It downloads and, by default, stores the entire history of Obsidian Seal Coin transactions, which requires several hundred gigabytes or more of disk space. Depending on the speed of your computer and network connection, the synchronization process can take anywhere from a few hours to several days or more.

To download Obsidian Seal Coin, visit [obsidiansealcoin.org](https://obsidiansealcoin.org/en/download/).

Running
---------------------
The following are some helpful notes on how to run Obsidian Seal Coin on your native platform.

### Unix

Unpack the files into a directory and run:

- `bin/obscoin-qt` (GUI) or
- `bin/obscoind` (headless)
- `bin/obscoin` (wrapper command)

The `obscoin` command supports subcommands like `obscoin gui`, `obscoin node`, and `obscoin rpc` exposing different functionality. Subcommands can be listed with `obscoin help`.

### Windows

Unpack the files into a directory, and then run obscoin-qt.exe.

### macOS

Drag Obsidian Seal Coin to your applications folder, and then run Obsidian Seal Coin.

### Need Help?

* See the documentation at the [Obsidian Seal Coin Wiki](https://en.obsidiansealcoin.org/wiki/Main_Page)
for help and more information.
* Ask for help on [Obsidian Seal Coin StackExchange](https://obscoin.stackexchange.com).
* Ask for help on #obscoin on Libera Chat. If you don't have an IRC client, you can use [web.libera.chat](https://web.libera.chat/#obscoin).
* Ask for help on the [ObscoinTalk](https://obscointalk.org/) forums, in the [Technical Support board](https://obscointalk.org/index.php?board=4.0).

Building
---------------------
The following are developer notes on how to build Obsidian Seal Coin on your native platform. They are not complete guides, but include notes on the necessary libraries, compile flags, etc.

- [Dependencies](dependencies.md)
- [macOS Build Notes](build-osx.md)
- [Unix Build Notes](build-unix.md)
- [Windows Build Notes](build-windows-native.md)

Development
---------------------
The Obsidian Seal Coin repo's [root README](/README.md) contains relevant information on the development process and automated testing.

- [Developer Notes](developer-notes.md)
- [Productivity Notes](productivity.md)
- [Release Process](release-process.md)
- [Source Code Documentation (External Link)](https://doxygen.obsidiansealcoin.org/)
- [Translation Process](translation_process.md)
- [Translation Strings Policy](translation_strings_policy.md)
- [JSON-RPC Interface](JSON-RPC-interface.md)
- [Unauthenticated REST Interface](REST-interface.md)
- [BIPS](bips.md)
- [Dnsseed Policy](dnsseed-policy.md)
- [Benchmarking](benchmarking.md)
- [Internal Design Docs](design/)

### Resources
* Discuss on the [ObscoinTalk](https://obscointalk.org/) forums, in the [Development & Technical Discussion board](https://obscointalk.org/index.php?board=6.0).
* Discuss project-specific development on #obscoin-core-dev on Libera Chat. If you don't have an IRC client, you can use [web.libera.chat](https://web.libera.chat/#obscoin-core-dev).

### Miscellaneous
- [Assets Attribution](assets-attribution.md)
- [obscoin.conf Configuration File](obscoin-conf.md)
- [CJDNS Support](cjdns.md)
- [Files](files.md)
- [Fuzz-testing](fuzzing.md)
- [I2P Support](i2p.md)
- [Init Scripts (systemd/upstart/openrc)](init.md)
- [Managing Wallets](managing-wallets.md)
- [Multisig Tutorial](multisig-tutorial.md)
- [Offline Signing Tutorial](offline-signing-tutorial.md)
- [P2P bad ports definition and list](p2p-bad-ports.md)
- [PSBT support](psbt.md)
- [Reduce Memory](reduce-memory.md)
- [Reduce Traffic](reduce-traffic.md)
- [Tor Support](tor.md)
- [Transaction Relay Policy](policy/README.md)
- [ZMQ](zmq.md)

License
---------------------
Distributed under the [MIT software license](/COPYING).
