#!/usr/bin/env python3
# Copyright (c) 2018-present The Bitcoin Core developers
# Distributed under the MIT software license, see the accompanying
# file COPYING or http://www.opensource.org/licenses/mit-license.php.
"""Test the deriveaddresses rpc call."""
from test_framework.test_framework import ObscoinTestFramework
from test_framework.descriptors import descsum_create
from test_framework.util import assert_equal, assert_raises_rpc_error

class DeriveaddressesTest(ObscoinTestFramework):
    def set_test_params(self):
        self.num_nodes = 1

    def run_test(self):
        assert_raises_rpc_error(-5, "Missing checksum", self.nodes[0].deriveaddresses, "a")

        descriptor = "wpkh(eXBVHVRhPYXameQYBiksoH5LNpM1EEHik3AUzDyaguYQHdUF6BVpS2y5redQYY8iS7hyRLYxaP36EdqMQNnQzn3X5XQcBE6gmL8X32CoiyFet4Qs/1/1/0)#m4l0pn9m"
        address = "obsrt1qjqmxmkpmxt80xz4y3746zgt0q3u3ferrwn7s80"
        assert_equal(self.nodes[0].deriveaddresses(descriptor), [address])

        descriptor = descriptor[:-9]
        assert_raises_rpc_error(-5, "Missing checksum", self.nodes[0].deriveaddresses, descriptor)

        descriptor_pubkey = "wpkh(eXBVmqrb41mn76qiAoBjw2REaZzGPdCNfoSqwTwLUwbeN6irtHnscbyEsvCkkvbkSe1meqa7LSo4vhmXqYy8NQFAdZandtjczfNCiAokZPMRBcgv/1/1/0)#syfqagqy"
        address = "obsrt1qjqmxmkpmxt80xz4y3746zgt0q3u3ferrwn7s80"
        assert_equal(self.nodes[0].deriveaddresses(descriptor_pubkey), [address])

        ranged_descriptor = "wpkh(eXBVHVRhPYXameQYBiksoH5LNpM1EEHik3AUzDyaguYQHdUF6BVpS2y5redQYY8iS7hyRLYxaP36EdqMQNnQzn3X5XQcBE6gmL8X32CoiyFet4Qs/1/1/*)#lyns0f9c"
        assert_equal(self.nodes[0].deriveaddresses(ranged_descriptor, [1, 2]), ["obsrt1qhku5rq7jz8ulufe2y6fkcpnlvpsta7rq2nkz8l", "obsrt1qpgptk2gvshyl0s9lqshsmx932l9ccsv29jgyhm"])
        assert_equal(self.nodes[0].deriveaddresses(ranged_descriptor, 2), [address, "obsrt1qhku5rq7jz8ulufe2y6fkcpnlvpsta7rq2nkz8l", "obsrt1qpgptk2gvshyl0s9lqshsmx932l9ccsv29jgyhm"])

        ranged_descriptor = descsum_create("wpkh(eXBVHVRhPYXameQYBiksoH5LNpM1EEHik3AUzDyaguYQHdUF6BVpS2y5redQYY8iS7hyRLYxaP36EdqMQNnQzn3X5XQcBE6gmL8X32CoiyFet4Qs/1/<0;1>/*)")
        assert_equal(self.nodes[0].deriveaddresses(ranged_descriptor, [1, 2]), [["obsrt1q7c8mdmdktrzs8xgpjmqw90tjn65j5a3ydfknmg", "obsrt1qs6n37uzu0v0qfzf0r0csm0dwa7prc0v5rm0qw5"], ["obsrt1qhku5rq7jz8ulufe2y6fkcpnlvpsta7rq2nkz8l", "obsrt1qpgptk2gvshyl0s9lqshsmx932l9ccsv29jgyhm"]])

        assert_raises_rpc_error(-8, "Range should not be specified for an un-ranged descriptor", self.nodes[0].deriveaddresses, descsum_create("wpkh(eXBVHVRhPYXameQYBiksoH5LNpM1EEHik3AUzDyaguYQHdUF6BVpS2y5redQYY8iS7hyRLYxaP36EdqMQNnQzn3X5XQcBE6gmL8X32CoiyFet4Qs/1/1/0)"), [0, 2])

        assert_raises_rpc_error(-8, "Range must be specified for a ranged descriptor", self.nodes[0].deriveaddresses, descsum_create("wpkh(eXBVHVRhPYXameQYBiksoH5LNpM1EEHik3AUzDyaguYQHdUF6BVpS2y5redQYY8iS7hyRLYxaP36EdqMQNnQzn3X5XQcBE6gmL8X32CoiyFet4Qs/1/1/*)"))
        assert_raises_rpc_error(-8, "Range must be specified for a ranged descriptor", self.nodes[0].deriveaddresses, descsum_create("wpkh(eXBVHVRhPYXameQYBiksoH5LNpM1EEHik3AUzDyaguYQHdUF6BVpS2y5redQYY8iS7hyRLYxaP36EdqMQNnQzn3X5XQcBE6gmL8X32CoiyFet4Qs/1/1/*)"), None)

        assert_raises_rpc_error(-8, "End of range is too high", self.nodes[0].deriveaddresses, descsum_create("wpkh(eXBVHVRhPYXameQYBiksoH5LNpM1EEHik3AUzDyaguYQHdUF6BVpS2y5redQYY8iS7hyRLYxaP36EdqMQNnQzn3X5XQcBE6gmL8X32CoiyFet4Qs/1/1/*)"), 10000000000)

        assert_raises_rpc_error(-8, "Range is too large", self.nodes[0].deriveaddresses, descsum_create("wpkh(eXBVHVRhPYXameQYBiksoH5LNpM1EEHik3AUzDyaguYQHdUF6BVpS2y5redQYY8iS7hyRLYxaP36EdqMQNnQzn3X5XQcBE6gmL8X32CoiyFet4Qs/1/1/*)"), [1000000000, 2000000000])

        assert_raises_rpc_error(-8, "Range specified as [begin,end] must not have begin after end", self.nodes[0].deriveaddresses, descsum_create("wpkh(eXBVHVRhPYXameQYBiksoH5LNpM1EEHik3AUzDyaguYQHdUF6BVpS2y5redQYY8iS7hyRLYxaP36EdqMQNnQzn3X5XQcBE6gmL8X32CoiyFet4Qs/1/1/*)"), [2, 0])

        assert_raises_rpc_error(-8, "Range should be greater or equal than 0", self.nodes[0].deriveaddresses, descsum_create("wpkh(eXBVHVRhPYXameQYBiksoH5LNpM1EEHik3AUzDyaguYQHdUF6BVpS2y5redQYY8iS7hyRLYxaP36EdqMQNnQzn3X5XQcBE6gmL8X32CoiyFet4Qs/1/1/*)"), [-1, 0])

        combo_descriptor = descsum_create("combo(eXBVHVRhPYXameQYBiksoH5LNpM1EEHik3AUzDyaguYQHdUF6BVpS2y5redQYY8iS7hyRLYxaP36EdqMQNnQzn3X5XQcBE6gmL8X32CoiyFet4Qs/1/1/0)")
        assert_equal(self.nodes[0].deriveaddresses(combo_descriptor), ["2E3dgoXxgJ4Br9hE4RCfWyReetbZ14V7Gzv", address, "2CZomJfWuCWBV3aFvEFPdc1zPwdmAN4dAHc"])

        # P2PK does not have a valid address
        assert_raises_rpc_error(-5, "Descriptor does not have a corresponding address", self.nodes[0].deriveaddresses, descsum_create("pk(eXBVHVRhPYXameQYBiksoH5LNpM1EEHik3AUzDyaguYQHdUF6BVpS2y5redQYY8iS7hyRLYxaP36EdqMQNnQzn3X5XQcBE6gmL8X32CoiyFet4Qs)"))

        # Before #26275, obscoind would crash when deriveaddresses was
        # called with derivation index 2147483647, which is the maximum
        # positive value of a signed int32, and - currently - the
        # maximum value that the deriveaddresses obscoin RPC call
        # accepts as derivation index.
        assert_equal(self.nodes[0].deriveaddresses(descsum_create("wpkh(eXBVHVRhPYXameQYBiksoH5LNpM1EEHik3AUzDyaguYQHdUF6BVpS2y5redQYY8iS7hyRLYxaP36EdqMQNnQzn3X5XQcBE6gmL8X32CoiyFet4Qs/1/1/*)"), [2147483647, 2147483647]), ["obsrt1qtzs23vgzpreks5gtygwxf8tv5rldxvvsm0z9un"])

        hardened_without_privkey_descriptor = descsum_create("wpkh(eXBVmqrb41mn76qiAoBjw2REaZzGPdCNfoSqwTwLUwbeN6irtHnscbyEsvCkkvbkSe1meqa7LSo4vhmXqYy8NQFAdZandtjczfNCiAokZPMRBcgv/1'/1/0)")
        assert_raises_rpc_error(-5, "Cannot derive script without private keys", self.nodes[0].deriveaddresses, hardened_without_privkey_descriptor)

        bare_multisig_descriptor = descsum_create("multi(1,eXBVmqrb41mn76qiAoBjw2REaZzGPdCNfoSqwTwLUwbeN6irtHnscbyEsvCkkvbkSe1meqa7LSo4vhmXqYy8NQFAdZandtjczfNCiAokZPMRBcgv/1/1/0,eXBVmqrb41mn76qiAoBjw2REaZzGPdCNfoSqwTwLUwbeN6irtHnscbyEsvCkkvbkSe1meqa7LSo4vhmXqYy8NQFAdZandtjczfNCiAokZPMRBcgv/1/1/1)")
        assert_raises_rpc_error(-5, "Descriptor does not have a corresponding address", self.nodes[0].deriveaddresses, bare_multisig_descriptor)

if __name__ == '__main__':
    DeriveaddressesTest(__file__).main()
