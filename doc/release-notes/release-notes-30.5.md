v30.5 Release Notes
===================

Obsidian Seal Coin version v30.5 is now available from:

  <https://obscoincore.org/bin/obscoin-core-30.5/>

This release includes various bug fixes and performance
improvements, as well as updated translations.

Please report bugs using the issue tracker at GitHub:

  <https://github.com/obscoin/obscoin/issues>

To receive security and update notifications, please subscribe to:

  <https://obscoincore.org/en/list/announcements/join/>

How to Upgrade
==============

If you are running an older version, shut it down. Wait until it has completely
shut down (which might take a few minutes in some cases), then run the
installer (on Windows) or just copy over `/Applications/Obsidian Seal Coin-Qt` (on macOS)
or `bin/` and `libexec/` (on Linux).

Upgrading directly from a version of Obsidian Seal Coin that has reached its EOL is
possible, but it might take some time if the data directory needs to be migrated. Old
wallet versions of Obsidian Seal Coin are generally supported.

Compatibility
==============

Obsidian Seal Coin is supported and tested on operating systems using the
Linux Kernel 3.17+, macOS 13+, and Windows 10+. Obsidian Seal Coin
Core should also work on most other Unix-like systems but is not as
frequently tested on them. It is not recommended to use Obsidian Seal Coin on
unsupported systems.

Notable changes
===============

### Net

- #35878 net_processing: process unique tx INVs only

### CI

- #33693 ci: use pycapnp 2.2.1
- #35348 ci: switch to GitHub cache for all runners
- #35441 ci: inline runner selection
- #35571 ci: use warp docker buildkit cache

Credits
=======

Thanks to everyone who directly contributed to this release:

- fanquake
- Greg Sanders
- willcl-ark

As well as to everyone that helped with translations on
[Transifex](https://explore.transifex.com/obscoin/obscoin/).
