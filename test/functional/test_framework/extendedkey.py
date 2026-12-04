#!/usr/bin/env python3
# Copyright (c) 2026-present The Bitcoin Core developers
# Distributed under the MIT software license, see the accompanying
# file COPYING or http://www.opensource.org/licenses/mit-license.php.
"""Base classes for creating dynamic xprvs and xpubs. Only basic
functionality of BIP32 is provided here. These classes work over
the ECKey and ECPubKey classes in the key.py."""

import hashlib
import hmac
import unittest

from test_framework.address import byte_to_base58
from test_framework.crypto import secp256k1
from test_framework.key import (
    ECKey,
    ECPubKey,
    generate_privkey,
    ORDER,
)
from test_framework.script import hash160

BIP32_HARDENED = 0x80000000

def get_version(private=False, mainnet=False):
    if mainnet:
        if private:
            return bytes.fromhex("4F4253E4")
        return bytes.fromhex("4F42531E")

    if private:
        return bytes.fromhex("B0BDAC1B")
    return bytes.fromhex("B0BDACE1")

def hardened(index):
    assert 0 <= index < BIP32_HARDENED
    return index | BIP32_HARDENED

def derive_path(key, path, path_idx_parser):
    if path in ("", "m"):
        return key
    parts = path.split("/")
    if parts[0] == "m":
        parts = parts[1:]
    for part in parts:
        index = path_idx_parser(part)
        key = key._derive(index)

    return key

class ExtendedPrivateKey:
    def __init__(self, key, chaincode, depth=0, parent_fingerprint_bytes=b"\x00\x00\x00\x00", child_num=0):
        self.key = key
        self.chaincode = chaincode
        self.depth = depth
        self.parent_fingerprint_bytes = parent_fingerprint_bytes
        self.child_num = child_num

    @classmethod
    def from_seed(cls, seed):
        I = hmac.new(b"Obsidian Seal Coin seed", seed, hashlib.sha512).digest()

        secret = I[:32]
        chaincode = I[32:]

        secret_int = int.from_bytes(secret, "big")
        if secret_int == 0 or secret_int >= ORDER:
            raise ValueError("Invalid master key")

        key = ECKey()
        key.set(secret, compressed=True)

        return cls(key, chaincode)

    @classmethod
    def generate(cls):
        return cls.from_seed(generate_privkey())

    def _fingerprint(self):
        return hash160(self.key.get_pubkey().get_bytes())[:4]

    def _derive(self, index):
        if index >= BIP32_HARDENED:
            data = (b"\x00" + self.key.get_bytes() + index.to_bytes(4, "big"))
        else:
            data = (self.key.get_pubkey().get_bytes() + index.to_bytes(4, "big"))

        I = hmac.new(self.chaincode, data, hashlib.sha512).digest()
        IL = I[:32]
        IR = I[32:]

        IL_int = int.from_bytes(IL, "big")
        child_secret = (IL_int + int.from_bytes(self.key.get_bytes(), "big")) % ORDER
        # Per BIP32, if IL >= n or the child key is 0, the key is invalid. This is
        # astronomically unlikely (~1 in 2^127), so reject rather than retrying the next index.
        if IL_int >= ORDER or child_secret == 0:
            raise ValueError("Invalid BIP32 child key")

        child = ECKey()
        child.set(child_secret.to_bytes(32, 'big'), compressed=True)

        return ExtendedPrivateKey(child, IR, self.depth + 1, self._fingerprint(), index)

    def _serialize(self):
        return (bytes([self.depth]) + self.parent_fingerprint_bytes + self.child_num.to_bytes(4, "big") + self.chaincode + b"\x00" + self.key.get_bytes())

    def pubkey(self):
        return ExtendedPublicKey(self.key.get_pubkey(), self.chaincode, self.depth, self.parent_fingerprint_bytes, self.child_num)

    def derive_path(self, path):
        def path_idx_parser(part):
            if part.endswith(("h", "'")):
                return hardened(int(part[:-1]))
            return int(part)

        return derive_path(self, path, path_idx_parser)

    def to_string(self, mainnet=False):
        return byte_to_base58(self._serialize(), get_version(private=True, mainnet=mainnet))

class ExtendedPublicKey:
    def __init__(self, pubkey, chaincode, depth, parent_fingerprint_bytes, child_num):
        self.pubkey = pubkey
        self.chaincode = chaincode
        self.depth = depth
        self.parent_fingerprint_bytes = parent_fingerprint_bytes
        self.child_num = child_num

    def _fingerprint(self):
        return hash160(self.pubkey.get_bytes())[:4]

    def _derive(self, index):
        if index >= BIP32_HARDENED:
            raise ValueError("Cannot derive hardened child from xpub")

        data = (self.pubkey.get_bytes() + index.to_bytes(4, "big"))
        I = hmac.new(self.chaincode, data, hashlib.sha512).digest()
        IL = I[:32]
        IR = I[32:]

        IL_int = int.from_bytes(IL, "big")
        child_point = IL_int * secp256k1.G + self.pubkey.p
        # Per BIP32, if IL >= n or the resulting point is infinity, the key is invalid.
        if IL_int >= ORDER or child_point.infinity:
            raise ValueError("Invalid BIP32 child key")

        child_pubkey = ECPubKey()
        child_pubkey.set(child_point.to_bytes_compressed())

        return ExtendedPublicKey(child_pubkey, IR, self.depth + 1, self._fingerprint(), index)

    def _serialize(self):
        return (bytes([self.depth]) + self.parent_fingerprint_bytes + self.child_num.to_bytes(4, "big") + self.chaincode + self.pubkey.get_bytes())

    def derive_path(self, path):
        return derive_path(self, path, lambda x: int(x))

    def to_string(self, mainnet=False):
        return byte_to_base58(self._serialize(), get_version(private=False, mainnet=mainnet))

class TestFrameworkExtendedKey(unittest.TestCase):
    def test_bip32_vectors(self):
        vectors = [
            [
                "000102030405060708090a0b0c0d0e0f",
                [
                    ["m", "HpuRGgwmAE3xW4ubJtNZDC9yRaXPVXAzqVF74r87UbbLAvrRErQJWZogdixnVvgzBmyZznCnoyJdCxWCTYuQGYNnYM1GX6qNruEXMHFTH3Ki9cRe", "HpuQnLWsVkomAcURKowh5Sp5Dpt8L8GLuixk7cAMgZY66TboSk7FKzoXcTPSHYNemg2ipL97A9fpfketWdhXgphypLFEPZEP2DFisDVP2NijBn3j"],
                    ["m/0h", "HpuRGgzoKZhus2ia7eamntqedkdwb43UzQs37FWou4My9UkeJjzvbjh623nUM3Tyjg9ddJSm4VmpMMGxpBUr4EVLdRVv8yFzspGETkh5cAA6j9nD", "HpuQnLZuf6TiXaHQ8a9uf9VkRzzgRf8q4eagA1Z472Jj51W2WdhsRAgvznD88fAufvGhDw1kECF5tn6johzWdGD8yyYQqyLa6abdhzzGH6GX9PvT"],
                    ["m/0h/1", "HpuRGh3CSQ3LDz1m5oRQqjZt7SyocSGvQ86UJp9cxWUBaKnfL3Sp2PW2LSm4hixZ6Wnyi4KnToH6wxiJ9ydpVzsinFkS3gUgHgC7XRBQni28xCH5", "HpuQnLcJmvo8tXab6izYhzDyuhLYT3NGUMp7MaBsAUQwVrY3Xw9kqpVsKBBiVLdvnxHZXZBL8UKeyemo57MztnPgX6wKg1pUvDEtDVrprpfr74w8"],
                    ["m/0h/1/2h", "HpuRGh4U672vwEAQMR4wEghfr8YXgobp1dQtKTwtVmsJ7VQwusM7p2QAYVsba1nFizuSmNCErfUuJz51JnfK1eNGBdkA1grjiFThy28kvcDzDNuv", "HpuQnLdaRdnjbmjENLe56wMmeNuGXQhA5s8XNDz8hjp432AL7m44dTQ1XEJFMdS9ef6hQLy1KmL8SPgBFYr8Spqj43QD7P8Rka4T5FFWPqP8fYL8"],
                    ["m/0h/1/2h/2", "HpuRGh5iKpm7SJMpXVWu2tfSLxA3XgG1G4DAkrcRkG3x87sxSeREmaPwKiK9F1FzXp9CRYrfUa5A2wdF73pTBPLPFMdhzXxZcEoMPKhhKmfNymf3", "HpuQnLepfMWv6qveYR62u9KY9CWnNHMMLHvoocefxDzi3edLeY8Bb1PnJSjo2cuiqSb6TUrHRJGxiRBN8BHeU1deMEzbF9BVKJWQb9znnhQzPyve"],
                    ["m/0h/1/2h/2/1000000000", "HpuRGh8GUAJEafbQGmdAC7qNCyY4iaY8bkD4E25WJD1CNt7GYLDncBH4tL93xhXABe48hcApjaytFTsxtAAU9cus7qgrMQ5Um9dyNvG6n8EvEfrC", "HpuQnLhNoh43FDAEHhCJ4NVU1DtoZBdUfyvhGn7kWAwxJQrekDvjRcGus4ZhkKDx9mmQEvXNXhVP7Eq24CPajEEXx6CSpGYDhzNGGpWKZS17RvNT"],
                ]
            ],
            [
                "fffcf9f6f3f0edeae7e4e1dedbd8d5d2cfccc9c6c3c0bdbab7b4b1aeaba8a5a29f9c999693908d8a8784817e7b7875726f6c696663605d5a5754514e4b484542",
                [
                    ["m", "HpuRGgwmAE3xW4ubJskKTXBbUDViutRtAUXDFqTbyaaFigEuPfgoN13rQkRZWSESXiM3v8F3C9NTTMJuTBqkUDBTDXXuhFnZzenjA5obErAy3UP5", "HpuQnLWsVkomAcURKoKTKmqhGTrTkVXEEiErJbVrBYX1eCzHbZPkBS3hPUrDJ3trWs38Xid2zf4JhWYUo6L1RHy3umfvtLSuV8GMbKVJNx4c4r7g"],
                    ["m/0", "HpuRGgz9GNmv8tE6RSpe5DoDH7xcY539DqUW7HDTdfKJ6vDJHAzeQyRM4cSPsZUcQEs93NWFzPwAbqcb4pVvqC1cUAP1mcEhcqPFNCLR21dwsNu5", "HpuQnLZFbuXioRnvSNPmwUTK5NKMNg8VJ5C9A3FhqdG42SxgV4hbEQRC3Ls3fBB6dcdVQSXka5fZwtDvZU8KtphNG7BgDSyS3LcBEBKgekBB49AD"],
                    ["m/0/2147483647h", "HpuRGh2PHt5ZUDyxXeUuemEdnkXbSqiXB7UtmSs26K9YCfYdhTY1VYv192GKucGSWcn2XpYBYkM2Gi6xffpHXQYMCdJJK5dERjnVVsehhgWuhcUu", "HpuQnLbVdQqN8mYnYa43X1tjaztLHSosFMCXpCuGJH6J8CJ1uMExJyur7kgyhDv3uzhxCUe4tkjipphEKG49kat8pvqGabeBGWBduenpM5JyVXyW"],
                    ["m/0/2147483647h/1", "HpuRGh4EQA2kUSBvJrvAhT7vk5X2NZTsgMnSXBUVnNWcEVFeJmvWHUxsdQTovZb5H9fkvv2S1ywFVFNgqe7ET5w4QbeDbxWLJygLUfWSBRh4xWyU", "HpuQnLdLjgnZ8ykkKnVJZhn2YKsmDAZDkbW5ZwWjzLTNA212WfdT6uxic8tTiBGuhVZPwmSogDxJXiG4VZwYshi9mB2HUKaH427hcVp18CJqVF3q"],
                    ["m/0/2147483647h/1/2147483646h", "HpuRGh6PRfFPPMyE1V13ma3c3NMTAWcGYcF1k4gxh4jwAwEhL7UkBYX6RkqzHEwrzfQeLNLn3enkD6iqtn3x55QSgF2K7BYydPapsQugLVXDpAyX", "HpuQnLfVmC1C3uY42QaBdphhqciC17hccqxenpjCu2gh6Tz5Y1BgzyWwQVGe4rcXb41AjysxecvKziDGbb8ddwiphpCtaE4mcAoiyY6KfqQ2uYDe"],
                    ["m/0/2147483647h/1/2147483646h/2", "HpuRGh7xjrpfQrzN1PBsySuahYMLArL3uhUMwPqmkYyprGfKbgeK2n74MchceMVEdVD217Aim5JApw36TwSyrLx6qxTznDY4mB7ZechJdAoPbh8S", "HpuQnLh55PaU5QZC2Jm1qhZgVni51TRPywBzz9t1xWvamoQhoaMFrD6uLM8GRyC7m2TAU6Fbx6W5Ars2ezqvQrj2uSy28jg9GLJBMrtezEks86Cp"]
                ]
            ]
        ]

        for vector in vectors:
            seed = bytes.fromhex(vector[0])
            xprv = ExtendedPrivateKey.from_seed(seed)
            for seed_vector in vector[1]:
                path = seed_vector[0]
                derivedxprv = xprv.derive_path(path)
                self.assertEqual(derivedxprv.to_string(mainnet=True), seed_vector[1])
                self.assertEqual(derivedxprv.pubkey().to_string(mainnet=True), seed_vector[2])
