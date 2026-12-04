# Seeds

Utility to generate the seeds list that is compiled into the client
(see [src/chainparamsseeds.h](/src/chainparamsseeds.h) and other utilities in [contrib/seeds](/contrib/seeds)).

No fixed seeds are shipped with the Obsidian Seal Coin rebrand: the
`nodes_*.txt` data files are empty and `src/chainparamsseeds.h`
contains empty arrays. Bootstrap peers with `-dnsseed`,
`-seednode=`, or the download assistant instead.

To populate the seed lists from your own infrastructure:

1. Collect seed node addresses for each network into
   `seeds_main.txt`, `seeds_signet.txt`, `seeds_test.txt` and
   `seeds_testnet4.txt` (one `host:port` per line).
2. Optionally prepare an AS map data file (`asmap-filled.dat`).
3. Be sure to update `PATTERN_AGENT` in `makeseeds.py` to include the
   current version, and remove old versions as necessary (at a minimum
   when `SeedsServiceFlags()` changes its default return value, as
   those are the services which seeds are added to addrman with).
4. Update `MIN_BLOCKS` in `makeseeds.py` and the `-m`/`--minblocks`
   arguments below, as needed.
5. From the `/contrib/seeds` directory run:

```
python3 makeseeds.py -a asmap-filled.dat -s seeds_main.txt > nodes_main.txt
python3 makeseeds.py -a asmap-filled.dat -s seeds_signet.txt -m 266000 > nodes_signet.txt
python3 makeseeds.py -a asmap-filled.dat -s seeds_test.txt -m 4650000 > nodes_test.txt
python3 makeseeds.py -a asmap-filled.dat -s seeds_testnet4.txt -m 100000 > nodes_testnet4.txt
python3 generate-seeds.py . > ../../src/chainparamsseeds.h
```
