// Copyright (c) 2013-present The Bitcoin Core developers
// Distributed under the MIT software license, see the accompanying
// file COPYING or http://www.opensource.org/licenses/mit-license.php.

#include <boost/test/unit_test.hpp>

#include <clientversion.h>
#include <key.h>
#include <key_io.h>
#include <streams.h>
#include <test/util/common.h>
#include <test/util/setup_common.h>
#include <util/bip32.h>
#include <util/strencodings.h>

#include <string>
#include <vector>

namespace {

struct TestDerivation {
    std::string pub;
    std::string prv;
    unsigned int nChild;
};

struct TestVector {
    std::string strHexMaster;
    std::vector<TestDerivation> vDerive;

    explicit TestVector(std::string strHexMasterIn) : strHexMaster(strHexMasterIn) {}

    TestVector& operator()(std::string pub, std::string prv, unsigned int nChild) {
        vDerive.emplace_back();
        TestDerivation &der = vDerive.back();
        der.pub = pub;
        der.prv = prv;
        der.nChild = nChild;
        return *this;
    }
};

TestVector test1 =
  TestVector("000102030405060708090a0b0c0d0e0f")
    ("HpuQnLWsVkomAcURKo1AUaTrWwd3hLUNTcfCsF2uJ9WV4WzCGrRGvHycFY3Uj411vLb6uxnU4QXq3e9jYrobBtGx4jLRdYpef8YAFLPmabKvxiNw",
     "HpuRGgwmAE3xW4ubJsS2cKokihGJrjP2PNwZpUzf6BZj8zEp4xiL6rymGocpwSKtZmiDoyAU6wGpauEmHAQFStjcFptY5xi4spFS8AJHjrNjBusY",
     BIP32_HARDENED_FLAG)
    ("HpuQnLZ8ukX4dhjYJwcJBnDj9pf9ofHvozjgsveLC7bsBVBPZDha6iD9LfBq8qGad5u1SxzkdGmNUNnodqCZKqJgSoDtMkTSv3r4TrKu8tvXNHUs",
     "HpuRGgz2aDmFyAAiJ23AKXZdMaJQy4Cajm23qAc5z9f7FxS1MKzdHHDJMvmBMDbEuBRbmgDMoJa9THbc9tAHAYKtScxcc2ak24D91sJvbHVKyrzQ",
     1)
    ("HpuQnLbK2xJcX6SRNn4LdWUd2RQ3TifuuzmRAry12hsdzRpBmTF5ES1ZeckjNFM3CVqinviNg4BpaVPJ7RWJ9JdrLUsiJ3fHmXV4jV4RvBvTkP84",
     "HpuRGh2ChRYorYsbMrVCmFpXEB3Jd7aZqm3n86vkpjvt4u4oZZY8R11iftL5adeRxnMNp8J7V7PjtNJZa26oPffgRQ873YMhk7xusY7ExpT6Thp4",
     BIP32_HARDENED_FLAG | 2)
    ("HpuQnLdvJzqSNoKGneE8im52PnQ5bwpnSGK1ACWEhxCw9bgZCs6GMEmQ5XCHHoNE2wiA7HEUQfZoBsKs5sqSS1jPsYKs8dZFucS8RCkM4HBRYJSd",
     "HpuRGh4oyU5diFkSmiezrWQvbY3LmLjSN2bN7STzVzGBE4wAzyPKXomZ6nmdWBgeakatJdm8shrgoniPUFJY9FgbcXDYhtyGJGu9p9NzBT4WagTu",
     2)
    ("HpuQnLg9hqGZKynwmihcSTLEUfuEv2e5AtuKMdz81DATcv87pEBtiJY6SimkDUhDRMWJqkYbaoaH8v4mCSFnS72q5FvLPYLp6Sd2FDSFuRmdorEE",
     "HpuRGh73NJWkfSE7ko8UaCg8gRYW5RYj6fBgJswsoFDhhPNjcLUwtsYFTzM6Rs143DFHjhZGaKmvNhXqdiVSbT78xic8kJDMPpyyXJMTLxaWQjRr",
     1000000000)
    ("HpuQnLhsUJxAa6vKyF3PtZsoCycEupseUiQ8PSEWZTSqm8CWJwKJ6pxM6ysuH7X8NCmPZEEt8JvCwTGTo2gBTCtKv7BVWQtEBF6bt2PspfteUCCr",
     "HpuRGh8m8nCMuZMVxKUG2KDhQjFW5DnJQUgVLgCGMVW5qbT873cMHPxW8FTFVVrqF8AQpJxfq78uKYaNkifSxzB9gqZnHdi7cwtjEah1hhgMUEKB",
     0);

TestVector test2 =
  TestVector("fffcf9f6f3f0edeae7e4e1dedbd8d5d2cfccc9c6c3c0bdbab7b4b1aeaba8a5a29f9c999693908d8a8784817e7b7875726f6c696663605d5a5754514e4b484542")
    ("HpuQnLWsVkomAcURKncfogcvoPpmTafWtJHTgvch2STDtVNK99QJ7U8PBxweKQ76u3qTssLhrKCVD3EEoabKR1TsDsFRaQkr7y2euemSgsDyU9hr",
     "HpuRGgwmAE3xW4ubJs3XwRxq19U2cyaAp4ZpeAaSpUWTxxcvwFhMJ38YDEWzXnPfcxDmuDDDXgZH3BLoUFvyYw9zxSFrrR897xbLrjYuyDJABen4",
     0)
    ("HpuQnLa9F2XT86VFQJtG6pQJgTdAywdG91FwyUnSPcGFLZnB6qNk63PjG7nDZya4nqvUK5fC2BRUxSK5mjkk6tcZeCr5rgoansNoHnFZMJTNeSdZ",
     "HpuRGh12uVmeTYvRPPK8EZkCtDGS9LXv4mYJvikCBeKVR32ntwfoGcPtHPMZnMtwRbHcjcsTMaZgmcWDbcScNVSW1NV2FRJZBM5WbrxpXaeJcYV5",
     0xFFFFFFFF)
    ("HpuQnLbJJH8UeUPRWUkUHErJKvxrYLNV3Yk7fZwWvXfA7DWwVHfyYfH9aKr1AaxJubf5QsB7ZqGLZjXWNQRcSfX3kvzYVDtCrE74Jedpx9H7uqnN",
     "HpuRGh2BxkNfyvpbVZBLQzCCXgc7hjH8yK2UcouGiZiQBgmZHPy2jEHJbbRMNyFRQKYMDX6nFMatQfWii3gM9Dp78wnTor2nX7bErekA4M1JzU7U",
     1)
    ("HpuQnLe7Gh9Tae2ihaN9RJWSttunmfuMYew2vtP1nNipSXQHvxVqhxngHDkPYRkW3PXmhTMa7fuRoNepCVDsTaRUiCL1PpAQhSeVWaQVuPjeQvoc",
     "HpuRGh4zwAPev6Ttgeo1Z3rM6eZ3w4p1URDPt8LmaQn4Wzeuj4nttXnqJVKjkp3d2MFYuq48x6sxo54PvNP8JGhdWxGH6yoKKxhDF8YanpiRWwvq",
     0xFFFFFFFE)
    ("HpuQnLfHJc7PwFRgQsKP22zGSGRUxadpuhufRv5jfuSWrNAZBQrAe4TcHkGke4QdYauJ9QoDkUQVWRG948s2rGJbDughr64jBzwavSdaUvb7QnxJ",
     "HpuRGh6Ay5MbGhrrPwkF9nLAe24k7yYUqUC2PA3VTwVkvqRAyX9DpdTmK1r6rSkMQyfwCNdReQhjnTRyWBWDfneY1e6xGojre6uEsU8bJtQjf6hw",
     2)
    ("HpuQnLgeLZYcSmbzecaZum4Q8FArvyhN1xEaWaFMZKDsLzxQmV3WDE6Y3vqhe8ohpiUeqvrRykKzvJyA3dJ6M6QH8DwZRjEZGwJsf7vmfbF7pKoJ",
     "HpuRGh7Y12nonE3Adh1S3WQJKzp86Nc1wiWwTpD7MMH7RUD2ZbLZPo6h5CR3rXA2R8h2GQwHNhTNbuXpCE47BWxuEh5gzcbN9AKNbAVvry3QLX9q",
     0);

TestVector test3 =
  TestVector("4b381541583be4423346c643850da4b320e46a87ae3d2a4e6da11eba819cd4acba45d239319ac14f863b8d5ab5a0d0c64d2e8a1e7d1457df2e5a3c51c73235be")
    ("HpuQnLWsVkomAcURKmg7yD1Rbbp2VTJqz49cxdxTaqkFSm4Pw7eXP8Gd9vCsqt6dssS3X3RTi9CNDRu4f1txKrAufHb5iXzkLhb6kSUxPPkiF2dH",
     "HpuRGgwmAE3xW4ubJr6z6xMKoMTHerDVupRyusvDNsoVXEK1jDwaZhGnBBnE4GPPnuF1EHutHFUy95mYBcaasAb9PDjN6wQhmA2gq2GaKsGaxP87",
      BIP32_HARDENED_FLAG)
    ("HpuQnLZEhVmbJHqnfyDDNS9m6f4nA9fTND12s3ShXeywHhNKJNfeqhmQ1zffZBpUPbneGEnxYvA7xGrG9eMtfnQqqrqMfD6hEFSbYvfKJ46Yquag",
     "HpuRGgz8My1ndkGxf3e5WBVfJQi3KYa7HyHPpHQTKh3BNAcw6Uxi2GmZ3GF1ma9k9FCL9k4XhGRm1jWAeG8E1joj8yVZjNYcouBxe9HXypbmr91o",
      0);

TestVector test4 =
  TestVector("3ddd5602285899a946114506157c7997e5444528f3003f6134712147db19b678")
    ("HpuQnLWsVkomAcURKojdY3jnQQZVP5YS9yQ2ht69zDUw2dbEcxYLiLBDv8RRwaDtYtsdacxbGHsbQNfqPpmjTGNvaNSwdJR3RFu4ZM5dcUXKbRJZ",
     "HpuRGgwmAE3xW4ubJtAVfo5gcACkYUT65jgPf83unFYB76qrR4qPtuBNwPzn9xYfuuyQQsNquMfrH26jxFbD9pgQJJZ2VSeZoCuaVJQSUdMhrcmB",
     BIP32_HARDENED_FLAG)
    ("HpuQnLa2c9BspzEXmScefg4iBQxb9XUKRghZFdPmeZT71H3JbT5PptWeeGU7HjpAJvVzi34MdEuz1ybmeMhRWyANyTkzfLjUP8i9wPtBfGwjP5Ap",
     "HpuRGgzvGcS5ASfhkX3WoRQcPAbrJvNyMSyvCsMXSbWM5kHvPZNT1TWofY3TW86b9xnamqMsLtF2WLYr3CFQFS44wKBuRJ2sUQq2VHfUHNF9CXt2",
     BIP32_HARDENED_FLAG | 1)
    ("HpuQnLcAHoBGqVxaN7mWJpLd5WqAzhQVWBdG4HKpULCdCwEQ3EAiLm18MVb5AdkvqmgdPcqxz8gv8S47dLBkRRmC8B3w2gXKS6SdtGJYZLYE92Nf",
     "HpuRGh33xGRUAxPkMCCNSZgXHGUSA6K9Rwud1XHaGNFsHQV1qLTmXL1HNmARP24ZF2Bcbv8GT4qrU7BwuuDDxpz24baNeYNaVWsGp9M1yToJz1ok",
     0);

const std::vector<std::string> TEST5 = {
    "HpuQnLWsVkomAcURKmf4w5VWK5xW6NPktP41FqJUxhcY22vdgjK1T3LGf9CLWbK4W5TSfhCJ91Entq554zXuVBFJdJVxPeVixrCtgTcof2ZKHBa6",
    "HpuRGgwmAE3xW4ubJr5w4pqQWqbmFmJQp9LND5GEkjfn6WBFUqc4dcLRgQmgiyqr3FYwfmxSAdsC6Y1uZ161J7W9xyonxksYycvw8w6aDZX8JmMZ",
    "HpuQnLWsVkomAcURKmf4w5VWK5xW6NPktP41FqJUxhcY22vdgjK1T3LGf9CLWbSqUnPEo6u13YX7iTPZ4opJaqhmVuKKto41PpoeGSEqCzx6A67i",
    "HpuRGgwmAE3xW4ubJr5w4pqQWqbmFmJQp9LND5GEkjfn6WBFUqc4dcLRgQmgiyrD9eDdAd5T2fm1Uh2BeJVcCFjmns3rGUdqTpich6Q4sYN2fojX",
    "HpuQnLWsVkomAcURKmf4w5VWK5xW6NPktP41FqJUxhcY22vdgjK1T3LGf9CLWbM1FFgthYcyN94Nbjeh4wrWG6MvLxCoGS8o56MaaTGp3X7jymtK",
    "HpuRGgwmAE3xW4ubJr5w4pqQWqbmFmJQp9LND5GEkjfn6WBFUqc4dcLRgQmgiykNv7XH54oRMGJGMyHKeSXosWPvduwKe7id96GZ17S3i4VbK9AS",
    "HpuRGgwmb3nSbU13bvJ2zV6fa23BVKjHJtd6MZYHqS3pPdesT2wC3jekLsDonQGwz39A5qxieS9xfNoGGUBfmP5qTM3Ngn6J1tDkN2Yj3LCyXgn8",
    "HpuQnLWsvaYFG1ZscqsArjkmNGPvKvpdP8LjQKaY3PzaKAQFeve8sAebKbeTa1zzBVZtLtMxhpJaLcUqbVPAMVGgD6tAWXJTtf7qyBi2GngZUnuN",
    "HpuRGgwmAE3xW8hcThjvKy5x27PSsCA2NgBnmTxuGW6tv1XJP2ksjwZcvzTixhuSUiZVWjGviCtHn5LTadtUdLxdf6qwz7w8Yx2vn9bHV2UdMMaj",
    "HpuQnLWsVkomAgGSUdK4CDk3pMkBhoFNSuuRpE19UU3eqYGgavTpZNZTuitNkKdUgAzDmmgAmb2uTK22uf5yDT9UQrgjos9JRiw2PJkaiUvbTUP4",
    "DMwo58pR1QLEFihHiXPVykYB6fJmsTeHvyTp7hRThAtCX8CvYzgPcn8XnmdfHGMQzT7ayAmfo4z3gY5KfbrZWZ6St24UVf2Qgo6oujFktLHdHY4",
    "DMwo58pR1QLEFihHiXPVykYB6fJmsTeHvyTp7hRThAtCX8CvYzgPcn8XnmdfHPmHJiEDXkTiJTVV9rHEBUem2mwVbbNfvT2MTcAqj3nesx8uBf9",
    "HpuRGgwmAE3xW4ubJr5w4pqQWqbmFmJQp9LND5GEkjfn6WBFUqc4dcLRgQmgiyiSAwHq3DNk88Ugf4hheVDD6bHJvGEUmL5Z2r7s77n3KYYT7SmN",
    "HpuRGgwmAE3xW4ubJr5w4pqQWqbmFmJQp9LND5GEkjfn6WBFUqc4dcLRgQmgiykNv7XH54oRMGJGMyHKeSXonyXZjNv4rf1N9qQqgR92LGh6BHwZ",
    "HpuQnLWsVkomAcURKmf4w5VWK5xW6NPktP41FqJUxhcY22vdgjK1T3LGf9CLWbNwzRvLjQ3ebGsxJeEK4uB731UY4bue9DmsBLWGUSvpS1ELoqNX",
    "xprv9s21ZrQH143K3QTDL4LXw2F7HEK3wJUD2nW2nRk4stbPy6cq3jPPqjiChkVvvNKmPGJxWUtg6LnF5kejMRNNU3TGtRBeJgk33yuGBxrMPHL"
};

void RunTest(const TestVector& test)
{
    std::vector<std::byte> seed{ParseHex<std::byte>(test.strHexMaster)};
    CExtKey key;
    CExtPubKey pubkey;
    key.SetSeed(seed);
    pubkey = key.Neuter();
    for (const TestDerivation &derive : test.vDerive) {
        // Test serialization round trip
        DataStream ss{};
        ss << key;
        ss << pubkey;
        BOOST_CHECK_EQUAL(ss.size(), 2 * BIP32_EXTKEY_SIZE);
        CExtKey key_deser;
        CExtPubKey pubkey_deser;
        ss >> key_deser;
        ss >> pubkey_deser;
        BOOST_CHECK_EQUAL(key_deser, key);
        BOOST_CHECK_EQUAL(pubkey_deser, pubkey);

        // Test private key
        BOOST_CHECK(EncodeExtKey(key) == derive.prv);
        BOOST_CHECK_EQUAL(DecodeExtKey(derive.prv), key); //ensure a base58 decoded key also matches

        // Test public key
        BOOST_CHECK(EncodeExtPubKey(pubkey) == derive.pub);
        BOOST_CHECK_EQUAL(DecodeExtPubKey(derive.pub), pubkey); //ensure a base58 decoded pubkey also matches

        // Derive new keys
        CExtKey keyNew;
        BOOST_CHECK(key.Derive(keyNew, derive.nChild));
        CExtPubKey pubkeyNew = keyNew.Neuter();
        if (!(derive.nChild & BIP32_HARDENED_FLAG)) {
            // Compare with public derivation
            CExtPubKey pubkeyNew2;
            BOOST_CHECK(pubkey.Derive(pubkeyNew2, derive.nChild));
            BOOST_CHECK_EQUAL(pubkeyNew, pubkeyNew2);
        }
        key = keyNew;
        pubkey = pubkeyNew;
    }
}

}  // namespace

BOOST_FIXTURE_TEST_SUITE(bip32_tests, BasicTestingSetup)

BOOST_AUTO_TEST_CASE(bip32_test1) {
    RunTest(test1);
}

BOOST_AUTO_TEST_CASE(bip32_test2) {
    RunTest(test2);
}

BOOST_AUTO_TEST_CASE(bip32_test3) {
    RunTest(test3);
}

BOOST_AUTO_TEST_CASE(bip32_test4) {
    RunTest(test4);
}

BOOST_AUTO_TEST_CASE(bip32_test5) {
    for (const auto& str : TEST5) {
        auto dec_extkey = DecodeExtKey(str);
        auto dec_extpubkey = DecodeExtPubKey(str);
        BOOST_CHECK_MESSAGE(!dec_extkey.key.IsValid(), "Decoding '" + str + "' as xprv should fail");
        BOOST_CHECK_MESSAGE(!dec_extpubkey.pubkey.IsValid(), "Decoding '" + str + "' as xpub should fail");
    }
}

BOOST_AUTO_TEST_CASE(bip32_deserialize_invalid)
{
    // A serialized extended key is exactly BIP32_EXTKEY_SIZE bytes. A shorter
    // stream must throw rather than read past the end.
    for (size_t len{0}; len < BIP32_EXTKEY_SIZE; ++len) {
        CExtKey key;
        CExtPubKey pubkey;
        DataStream ss_key{std::vector<unsigned char>(len)};
        DataStream ss_pubkey{std::vector<unsigned char>(len)};
        BOOST_CHECK_THROW(ss_key >> key, std::ios_base::failure);
        BOOST_CHECK_THROW(ss_pubkey >> pubkey, std::ios_base::failure);
    }

    // Serialize a valid depth-0 xprv/xpub to mutate below.
    const CExtKey master{DecodeExtKey(test1.vDerive[0].prv)};
    const CExtPubKey master_pub{master.Neuter()};
    BOOST_REQUIRE(master.nDepth == 0);
    std::vector<unsigned char> key_bytes, pubkey_bytes;
    {
        DataStream ss{};
        ss << master;
        const auto ss_span{MakeUCharSpan(ss)};
        key_bytes.assign(ss_span.begin(), ss_span.end());
        DataStream sp{};
        sp << master_pub;
        const auto sp_span{MakeUCharSpan(sp)};
        pubkey_bytes.assign(sp_span.begin(), sp_span.end());
    }
    BOOST_CHECK_EQUAL(key_bytes.size(), BIP32_EXTKEY_SIZE);
    BOOST_CHECK_EQUAL(pubkey_bytes.size(), BIP32_EXTKEY_SIZE);

    // A longer stream is not invalid: exactly BIP32_EXTKEY_SIZE bytes are consumed
    // and the trailing byte is left unread.
    {
        std::vector<unsigned char> extra{key_bytes};
        extra.push_back(0);
        DataStream ss{extra};
        CExtKey key;
        ss >> key;
        BOOST_CHECK_EQUAL(key, master);
        BOOST_CHECK_EQUAL(ss.size(), 1);
    }
    {
        std::vector<unsigned char> extra{pubkey_bytes};
        extra.push_back(0);
        DataStream ss{extra};
        CExtPubKey pubkey;
        ss >> pubkey;
        BOOST_CHECK_EQUAL(pubkey, master_pub);
        BOOST_CHECK_EQUAL(ss.size(), 1);
    }

    const auto deser_extkey{[](std::vector<unsigned char> bytes) {
        DataStream ss{bytes};
        CExtKey key;
        ss >> key;
        return key;
    }};
    const auto deser_extpubkey{[](std::vector<unsigned char> bytes) {
        DataStream ss{bytes};
        CExtPubKey pubkey;
        ss >> pubkey;
        return pubkey;
    }};

    // Non-zero private key prefix (offset 41) => invalid.
    {
        auto bytes{key_bytes};
        bytes[41] = 1;
        BOOST_CHECK(!deser_extkey(bytes).key.IsValid());
    }
    // Non-zero child index with nDepth == 0 (offset 8) => invalid.
    {
        auto bytes{key_bytes};
        bytes[8] = 1;
        BOOST_CHECK(!deser_extkey(bytes).key.IsValid());
    }
    // Non-zero parent fingerprint with nDepth == 0 (offset 1) => invalid.
    {
        auto bytes{key_bytes};
        bytes[1] = 1;
        BOOST_CHECK(!deser_extkey(bytes).key.IsValid());
    }
    // Invalid public key header (offset 41) => invalid.
    {
        auto bytes{pubkey_bytes};
        bytes[41] = 0;
        BOOST_CHECK(!deser_extpubkey(bytes).pubkey.IsValid());
    }
    // Non-zero child index with nDepth == 0 (offset 8) => invalid.
    {
        auto bytes{pubkey_bytes};
        bytes[8] = 1;
        BOOST_CHECK(!deser_extpubkey(bytes).pubkey.IsValid());
    }
    // Non-zero parent fingerprint with nDepth == 0 (offset 1) => invalid.
    {
        auto bytes{pubkey_bytes};
        bytes[1] = 1;
        BOOST_CHECK(!deser_extpubkey(bytes).pubkey.IsValid());
    }
}

BOOST_AUTO_TEST_CASE(bip32_derive_ext_key)
{
    const CExtKey master{DecodeExtKey(test1.vDerive[0].prv)};
    const std::vector<uint32_t> path{test1.vDerive[0].nChild, test1.vDerive[1].nChild};
    const auto derived{DeriveExtKey(master, path)};
    BOOST_REQUIRE(derived);
    BOOST_CHECK(EncodeExtKey(derived->first) == test1.vDerive[2].prv);

    KeyOriginInfo expected_origin;
    expected_origin.fingerprint = master.id_key_fingerprint();
    expected_origin.path = path;
    BOOST_CHECK_EQUAL(derived->second, expected_origin);

    const auto root{DeriveExtKey(master, {})};
    BOOST_REQUIRE(root);
    BOOST_CHECK_EQUAL(root->first, master);
    expected_origin.path.clear();
    BOOST_CHECK_EQUAL(root->second, expected_origin);

    CExtKey max_depth{master};
    for (auto i{0}; i++ < 255;) {
        CExtKey next_key;
        BOOST_REQUIRE(max_depth.Derive(next_key, 0));
        max_depth = next_key;
    }
    BOOST_CHECK(!DeriveExtKey(max_depth, {0}));
}

BOOST_AUTO_TEST_CASE(bip32_has_hardened_derivation)
{
    const std::vector<uint32_t> empty;
    const std::vector<uint32_t> unhardened{0, 1, 2};
    const std::vector<uint32_t> hardened{BIP32_HARDENED_FLAG};
    const std::vector<uint32_t> mixed{0, BIP32_HARDENED_FLAG | 1, 2};
    BOOST_CHECK(!HasHardenedDerivation(empty));
    BOOST_CHECK(!HasHardenedDerivation(unhardened));
    BOOST_CHECK(HasHardenedDerivation(hardened));
    BOOST_CHECK(HasHardenedDerivation(mixed));
}

BOOST_AUTO_TEST_CASE(bip32_max_depth) {
    CExtKey key_parent{DecodeExtKey(test1.vDerive[0].prv)}, key_child;
    CExtPubKey pubkey_parent{DecodeExtPubKey(test1.vDerive[0].pub)}, pubkey_child;

    // We can derive up to the 255th depth..
    for (auto i = 0; i++ < 255;) {
        BOOST_CHECK(key_parent.Derive(key_child, 0));
        std::swap(key_parent, key_child);
        BOOST_CHECK(pubkey_parent.Derive(pubkey_child, 0));
        std::swap(pubkey_parent, pubkey_child);
    }

    // But trying to derive a non-existent 256th depth will fail!
    BOOST_CHECK(key_parent.nDepth == 255);
    BOOST_CHECK(pubkey_parent.nDepth == 255);
    BOOST_CHECK(!key_parent.Derive(key_child, 0));
    BOOST_CHECK(!pubkey_parent.Derive(pubkey_child, 0));
}

BOOST_AUTO_TEST_CASE(parse_hd_keypath)
{
    static constexpr uint32_t H0{0x80000000U}; // 0'
    static constexpr uint32_t H1{0x80000001U}; // 1'

    struct TestCase {
        bool is_valid;
        std::string keypath;
        std::vector<uint32_t> expected;
    };

    const std::vector<TestCase> tests{
        // 28 unhardened ones, no trailing slash
        {true,  "1/1/1/1/1/1/1/1/1/1/1/1/1/1/1/1/1/1/1/1/1/1/1/1/1/1/1/1",
                {1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1}},
        {false, "///////////////////////////", {}},
        // 26 unhardened ones, then hardened 1, then unhardened 1
        {true,  "1/1/1/1/1/1/1/1/1/1/1/1/1/1/1/1/1/1/1/1/1/1/1/1/1/1/1'/1",
                {1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,H1,1}},
        {false, "//////////////////////////'/", {}},
        // 27 unhardened ones, trailing slash ignored
        {true,  "1/1/1/1/1/1/1/1/1/1/1/1/1/1/1/1/1/1/1/1/1/1/1/1/1/1/1/",
                {1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1}},
        {false, "1///////////////////////////", {}},
        // 26 unhardened ones, hardened 1, trailing slash ignored
        {true,  "1/1/1/1/1/1/1/1/1/1/1/1/1/1/1/1/1/1/1/1/1/1/1/1/1/1/1'/",
                {1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,H1}},
        {false, "1/'//////////////////////////", {}},
        {true,  "", {}},
        {false, " ", {}},
        {true,  "0", {0}},
        {false, "O", {}},
        {true,  "0000'/0000'/0000'", {H0, H0, H0}},
        {false, "0000,/0000,/0000,", {}},
        {true,  "01234", {1234}},
        {false, "0x1234", {}},
        {true,  "1", {1}},
        {false, " 1", {}},
        {true,  "42", {42}},
        {false, "m42", {}},
        // A path element's numeric part is capped at 2^31-1; the top bit is
        // reserved for the hardened marker (h or ').
        {true,  "2147483647", {0x7FFFFFFF}},  // 0x7fffffff, largest normal index
        {false, "2147483648", {}},  // 0x80000000, would set the hardened bit
        {false, "4294967295", {}},  // 0xffffffff
        {false, "4294967296", {}},  // 0xffffffff + 1
        {true,  "m", {}},
        {false, "n", {}},
        {true,  "m/", {}},
        {false, "n/", {}},
        {true,  "m/0", {0}},
        {false, "n/0", {}},
        {true,  "m/0'", {H0}},
        {false, "m/0''", {}},

        {true,  "m/0h", {H0}},
        {false, "m/0hh", {}},
        {false, "m/0x", {}},
        {false, "m/0a", {}},
        {false, "m/0G", {}},
        {false, "m/h0", {}},
        {true,  "m/0h/1h/2h", {H0, H1, 0x80000002U}},
        {true,  "m/0'/0'", {H0, H0}},
        {true,  "m/0h/0h", {H0, H0}},
        {true,  "m/0'/0h", {H0, H0}},
        {false, "m/'0/0'", {}},
        {false, "m/h0/0'", {}},
        {true,  "m/0/0", {0, 0}},
        {false, "n/0/0", {}},
        {true,  "m/0/0/00", {0, 0, 0}},
        {false, "m/0/0/f00", {}},
        {true,  "m/0/0/000000000000000000000000000000000000000000000000000000000000000000000000000000000000", {0, 0, 0}},
        {false, "m/1/1/111111111111111111111111111111111111111111111111111111111111111111111111111111111111", {}},
        {true,  "m/0/00/0", {0, 0, 0}},
        {false, "m/0'/00/'0", {}},
        {true,  "m/1/", {1}},
        {false, "m/1//", {}},
        // The cap applies to every element, wherever it sits in the path.
        {true,  "m/2147483647", {0x7FFFFFFF}},
        {false, "m/2147483648", {}},
        {false, "m/4294967295", {}},
        {false, "m/4294967296", {}},
        {true,  "m/0/2147483647", {0, 0x7FFFFFFF}},
        {false, "m/0/2147483648", {}},
        {false, "m/0/4294967295", {}},
        {false, "m/0/4294967296", {}},
        {false, "1/2H/3H", {}},
        {false, "1/2h/3h ", {}},
        {false, "1/2h /3h", {}},
        {true,  "1/2h/3h", {1, 0x80000002, 0x80000003}},
        {true,  "1/2'/3h", {1, 0x80000002, 0x80000003}},
    };

    for (const auto& [is_valid, keypath_str, expected] : tests) {
        std::vector<uint32_t> keypath_num;
        const bool res1{ParseHDKeypath(keypath_str, keypath_num)};
        if (!is_valid) {
            BOOST_CHECK_EQUAL(res1, false);
        } else {
            BOOST_CHECK_EQUAL(res1, true);
            BOOST_REQUIRE_EQUAL(keypath_num.size(), expected.size());
            for (size_t i{0}; i < keypath_num.size(); ++i) {
                BOOST_CHECK_EQUAL(keypath_num[i], expected[i]);
            }

            // Round-trip test:
            const std::string keypath_str2{FormatHDKeypath(keypath_num, /*apostrophe=*/true)};
            // Note keypath_str2 may differ from keypath_str. Leading '/' is not parsed, it is removed
            std::string keypath_str2_adjusted{keypath_str2};
            if (keypath_str2_adjusted.starts_with('/')) {
                keypath_str2_adjusted.erase(0, 1);
            }
            std::vector<uint32_t> keypath_num2;
            BOOST_CHECK(ParseHDKeypath(keypath_str2_adjusted, keypath_num2));
            BOOST_REQUIRE_EQUAL(keypath_num2.size(), keypath_num.size());
            for (size_t i{0}; i < keypath_num2.size(); ++i) {
                BOOST_CHECK_EQUAL(keypath_num2[i], keypath_num[i]);
            }
            const std::string keypath_str3{FormatHDKeypath(keypath_num2, /*apostrophe=*/true)};
            BOOST_CHECK_EQUAL(keypath_str3, keypath_str2);
        }
    }
}

BOOST_AUTO_TEST_SUITE_END()
