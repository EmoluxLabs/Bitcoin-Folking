#!/usr/bin/env python3
# Copyright (c) 2023-present The Bitcoin Core developers
# Distributed under the MIT software license, see the accompanying
# file COPYING or http://www.opensource.org/licenses/mit-license.php.
"""Test validateaddress for main chain"""

from test_framework.test_framework import ObscoinTestFramework

from test_framework.util import assert_equal

INVALID_DATA = [
    # BIP 173 / BIP 350 vectors, re-encoded for the Obsidian Seal Coin HRP (obs/tobs).
    (
        "tc1qw508d6qejxtdg4y5r3zarvary0c5xw7kg3g4ty",
        "Invalid or unsupported Segwit (Bech32) or Base58 encoding.",
        [],
    ),
    (
        "obs1qw508d6qejxtdg4y5r3zarvary0c5xw7knzgyqk",
        "Invalid Bech32 checksum",
        [41],
    ),
    (
        "OBS13w508d6qejxtdg4y5r3zarvary0c5xw7k6w2px9",
        "Invalid character or mixed case",
        [5, 9, 11, 12, 13, 14, 15, 16, 17, 19, 21, 23, 24, 25, 26, 27, 28, 29, 31, 33, 34, 36, 38, 40, 41],
    ),
    (
        "obs1rw547nze6",
        "Version 1+ witness address must use Bech32m checksum",
        [],
    ),
    (
        "obs10w508d6qejxtdg4y5r3zarvary0c5xw7kw508d6qejxtdg4y5r3zarvary0c5xw7kw5tajyg3",
        "Version 1+ witness address must use Bech32m checksum",
        [],
    ),
    (
        "OBS1qr508d6qejxtdg4y5r3zarvaryvcngsvx",
        "Invalid character or mixed case",
        [4, 5, 9, 11, 12, 13, 14, 15, 16, 17, 19, 21, 23, 24, 25, 26, 27, 28, 29, 30, 31, 32, 33, 34, 35, 36],
    ),
    (
        "tobs1qrp33g0q5c5txsp9arysrx4k6zdkfs4nce4xj0gdcccefvpysxf3qqx3p7w",
        "Invalid or unsupported Segwit (Bech32) or Base58 encoding.",
        [],
    ),
    (
        "OBS1qw508d6qejxtdg4y5r3zarvary0c5xw7k9uv7y6",
        "Invalid character or mixed case",
        [4, 5, 9, 11, 12, 13, 14, 15, 16, 17, 19, 21, 23, 24, 25, 26, 27, 28, 29, 31, 33, 34, 36, 38, 39, 41],
    ),
    (
        "obs1zw508d6qejxtdg4y5r3zarvaryvq7yv39e",
        "Version 1+ witness address must use Bech32m checksum",
        [],
    ),
    (
        "tobs1qrp33g0q5c5txsp9arysrx4k6zdkfs4nce4xj0gdcccefvpysxf3pas95ru",
        "Invalid or unsupported Segwit (Bech32) or Base58 encoding.",
        [],
    ),
    (
        "obs12l9xn5",
        "Empty Bech32 data section",
        [],
    ),
    (
        "tc1p0xlxvlhemja6c4dqv22uapctqupfhlxm9h8z3k2e72q4k9hcz7vq5zuyut",
        "Invalid or unsupported Segwit (Bech32) or Base58 encoding.",
        [],
    ),
    (
        "obs1p0xlxvlhemja6c4dqv22uapctqupfhlxm9h8z3k2e72q4k9hcz7vqymc668",
        "Version 1+ witness address must use Bech32m checksum",
        [],
    ),
    (
        "tobs1z0xlxvlhemja6c4dqv22uapctqupfhlxm9h8z3k2e72q4k9hcz7vq8f9tte",
        "Invalid or unsupported Segwit (Bech32) or Base58 encoding.",
        [],
    ),
    (
        "OBS1s0xlxvlhemja6c4dqv22uapctqupfhlxm9h8z3k2e72q4k9hcz7vqhp3y52",
        "Invalid character or mixed case",
        [4, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 17, 19, 20, 21, 24, 25, 26, 27, 28, 29, 30, 31, 32, 33, 34, 35, 36, 38, 40, 42, 44, 47, 49, 51, 52, 53, 55, 56, 57, 58, 60],
    ),
    (
        "obs1qw508d6qejxtdg4y5r3zarvary0c5xw7kx7cgv5",
        "Version 0 witness address must use Bech32 checksum",
        [],
    ),
    (
        "tobs1q0xlxvlhemja6c4dqv22uapctqupfhlxm9h8z3k2e72q4k9hcz7vq9rudaw",
        "Invalid or unsupported Segwit (Bech32) or Base58 encoding.",
        [],
    ),
    (
        "obs1p38j9r5y49hruaue7wxjce0updqjuyyx0kh56v8s25huc6995vv0xntj",
        "Invalid padding in Bech32 data section",
        [],
    ),
    (
        "OBS130xlxvlhemja6c4dqv22uapctqupfhlxm9h8z3k2e72q4k9hcz7vqak3dvk",
        "Invalid character or mixed case",
        [6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 17, 19, 20, 21, 24, 25, 26, 27, 28, 29, 30, 31, 32, 33, 34, 35, 36, 38, 40, 42, 44, 47, 49, 51, 52, 53, 55, 56, 57, 58, 60, 61, 62],
    ),
    (
        "obs1pw5yx3f8p",
        "Invalid Bech32 address program size (1 byte)",
        [],
    ),
    (
        "obs1p0xlxvlhemja6c4dqv22uapctqupfhlxm9h8z3k2e72q4k9hcz7v8n0nx0muaewav25eqgdsj",
        "Invalid Bech32 address program size (41 bytes)",
        [],
    ),
    (
        "OBS1qr508d6qejxtdg4y5r3zarvaryvcngsvx",
        "Invalid character or mixed case",
        [4, 5, 9, 11, 12, 13, 14, 15, 16, 17, 19, 21, 23, 24, 25, 26, 27, 28, 29, 30, 31, 32, 33, 34, 35, 36],
    ),
    (
        "tobs1p0xlxvlhemja6c4dqv22uapctqupfhlxm9h8z3k2e72q4k9hcz7vq6gvgqs",
        "Invalid or unsupported Segwit (Bech32) or Base58 encoding.",
        [],
    ),
    (
        "obs1p0xlxvlhemja6c4dqv22uapctqupfhlxm9h8z3k2e72q4k9hcz7v07qdxyxze",
        "Invalid padding in Bech32 data section",
        [],
    ),
    (
        "tobs1p0xlxvlhemja6c4dqv22uapctqupfhlxm9h8z3k2e72q4k9hcz7vp87caaz",
        "Invalid or unsupported Segwit (Bech32) or Base58 encoding.",
        [],
    ),
    (
        "obs12l9xn5",
        "Empty Bech32 data section",
        [],
    ),
]
VALID_DATA = [
    # BIP 350 valid vectors, re-encoded for the Obsidian Seal Coin HRP (obs).
    (
        "OBS1QW508D6QEJXTDG4Y5R3ZARVARY0C5XW7KNZGYFK",
        "0014751e76e8199196d454941c45d1b3a323f1433bd6",
    ),
    (
        "obs1qrp33g0q5c5txsp9arysrx4k6zdkfs4nce4xj0gdcccefvpysxf3qtf4lpm",
        "00201863143c14c5166804bd19203356da136c985678cd4d27a1b8c6329604903262",
    ),
    (
        "obs1pw508d6qejxtdg4y5r3zarvary0c5xw7kw508d6qejxtdg4y5r3zarvary0c5xw7k5v3shp",
        "5128751e76e8199196d454941c45d1b3a323f1433bd6751e76e8199196d454941c45d1b3a323f1433bd6",
    ),
    (
        "OBS1SW50Q50VMH8",
        "6002751e",
    ),
    (
        "obs1zw508d6qejxtdg4y5r3zarvaryv6aenge",
        "5210751e76e8199196d454941c45d1b3a323",
    ),
    (
        "obs1qqqqqp399et2xygdj5xreqhjjvcmzhxw4aywxecjdzew6hylgvses8la3qp",
        "0020000000c4a5cad46221b2a187905e5266362b99d5e91c6ce24d165dab93e86433",
    ),
    (
        "obs1pqqqqp399et2xygdj5xreqhjjvcmzhxw4aywxecjdzew6hylgvsesdgacca",
        "5120000000c4a5cad46221b2a187905e5266362b99d5e91c6ce24d165dab93e86433",
    ),
    (
        "obs1p0xlxvlhemja6c4dqv22uapctqupfhlxm9h8z3k2e72q4k9hcz7vq38gkl9",
        "512079be667ef9dcbbac55a06295ce870b07029bfcdb2dce28d959f2815b16f81798",
    ),
    (
        "obs1pfeesvpnltu",
        "51024e73",
    ),
]


class ValidateAddressMainTest(ObscoinTestFramework):
    def set_test_params(self):
        self.setup_clean_chain = True
        self.chain = "main"
        self.num_nodes = 1
        self.extra_args = [["-prune=899"]] * self.num_nodes

    def check_valid(self, addr, spk):
        info = self.nodes[0].validateaddress(addr)
        assert_equal(info["isvalid"], True)
        assert_equal(info["scriptPubKey"], spk)
        assert "error" not in info
        assert "error_locations" not in info

    def check_invalid(self, addr, error_str, error_locations):
        res = self.nodes[0].validateaddress(addr)
        assert_equal(res["isvalid"], False)
        assert_equal(res["error"], error_str)
        assert_equal(res["error_locations"], error_locations)

    def test_validateaddress(self):
        for (addr, error, locs) in INVALID_DATA:
            self.check_invalid(addr, error, locs)
        for (addr, spk) in VALID_DATA:
            self.check_valid(addr, spk)

    def run_test(self):
        self.test_validateaddress()


if __name__ == "__main__":
    ValidateAddressMainTest(__file__).main()
