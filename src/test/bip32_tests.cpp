// Copyright (c) 2013-2022 The Bitcoin Core developers
// Distributed under the MIT software license, see the accompanying
// file COPYING or http://www.opensource.org/licenses/mit-license.php.

#include <boost/test/unit_test.hpp>

#include <clientversion.h>
#include <key.h>
#include <key_io.h>
#include <streams.h>
#include <test/util/setup_common.h>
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
    ("RpubLwKEkQep8J9qveSzwqswxFPPZEg1R8rmdmJLmyKHFqEL4rUm1S7E1fYYtDBT3WB3wMaJc88ocNtFANfzAztUbuqpNTujQVg5RC5z7QZ9zj6",
     "RprvQiKtLu7vHvbYiANXqpLwb7Sf1CqX1g8vGYNjyaufhVhMC49cTtnyTsE52wY9Xckz1pgN7B7ey5XwMrUqsm3pysqjamBWEyAUf5VF542V9Wf",
     0x80000000)
    ("RpubLyaek7xHDZGq5Fai9bkaqHVVt4EMoDLnKNjEk4hQE2RcS8mwRfeK8otxfUk9np5awZrsUMgEM1xL8me882crfoJYa6hzKoaHw8DYR2pUZsi",
     "RprvQkbJLcRPPBiXrmWF3aDaU9YmL2PsPkcvx9odwgHnfgtdZLSnt8L4b1aUpCtUwL8wisa4UUSXMSNp5cWZXML1mwvFedreUvsNN686WEdnct5",
     1)
    ("RpubM1kmwuWAcG9tuhd9sreTS2P9wSDToF55FhQ5LLUDAfDpfgH59U4d6NoC5ZCjCknvuHUvFn8LTcSoj5NwbMnkMT8UsJYqoSaZZrkKhv88Bk1",
     "RprvQnmRYPyGmtbbhDYgmq7T4tSRPQNyPnMDtUUUXx4bcKgqnswvbvkNYaUiEG5YYFuzAxKkHJ2xS9LEDZ2neh7zZ7QhAQpNYgeE2tSU342gvnz",
     0x80000002)
    ("RpubM4N3zSL2K91JmsRF8T3po2RJAb5z4nf4bEdkafmNLXbG5XUBxDu3zpM7daPZedEFFoaesA6wqZ1nBQXEJTLHQuHKTCWytPeFHYfToBadMQa",
     "RprvQqNhavo8UmT1ZPLn2RWpRtUZcZFVfKwDE1i9nHMknC4HCj93QgaoT22dnJJAWVRUgRM8skysrZA8SkmYEi3BgCrMX2NvhctAeABgfhbt6j4",
     2)
    ("RpubM6bSpsSyVcgHrLtxpiFugXacFQNihNyG2iX3qdHqey9sSd6Z1zbRCPp3JuNx4RNyj7hq1AattHutjpsEPkmV8VkaMz5AiaY5JEaJwpm3isX",
     "RprvQsc6RMv5fF7zdrpVigiuKPdshNYEHvFQfVbT3EtE6dctZpmQUTHAebVZTchcy9pukDUqVgDSmNcHuwfzS8aXsbSPvGU2Fhhso8erBCHP6Gv",
     1000000000)
    ("RpubM8KDJZ4Dck4VNggQwFpdzEac3dx2WsnHpxuc5ufys3YN9kVwYQr5TVy6wjHtugThCozNWWWhRVcVLFGFVcGKykuhEXVFX47i7CCEC24Pn7R",
     "RprvQuKru3XKnNWCACbwqEHdd6dsVc7Y7R4STjz1HXGNJi1PGxAnzsXpuhed6UUpt4wzMct6H3CPcR9Qv7gMyCbFzZ5wFmEFNcTb5UDCvJWY9Yi",
     0);

TestVector test2 =
  TestVector("fffcf9f6f3f0edeae7e4e1dedbd8d5d2cfccc9c6c3c0bdbab7b4b1aeaba8a5a29f9c999693908d8a8784817e7b7875726f6c696663605d5a5754514e4b484542")
    ("RpubLwKEkQep8J9qvFxL3zxEQT79oRpS6m7bKM654v47EDMCMqVxBatASZi9EKGRkkY1qup6Wnny1TPVtAQDJBodjpqmEQ7CEzAjjZm6PHbmctg",
     "RprvQiKtLu7vHvbYhmsrwyRE3KARFPywhJPjx8AUGXeVfspDV3Aoe3ZutmPfP1KCi8K5FsRnrTa7FBa8TPCwvBSXbFAW3BFkPK5DEL7URwSjExY",
     0)
    ("RpubLzaz28LmcJyvSXYdBnL7UFWgAPZgojbssWqSEj5ZJdDA3owvkrEEbQHPonEKYqYT4EJGP1niQYEU3KpuBLW45RW3WSqs9LK7s3skpWqwyDo",
     "RprvQmbdccosmwRdE3UA5ko777ZwcMjCQGt2WHuqSLfwkHgBB1cnDJuz3bxuxWb1MC9ufXfckTyqgLzFotqmUTwaXUKu3MfomoExMk22oF9e9qE",
     0xFFFFFFFF)
    ("RpubM1k3GjNHzDA2cPkocEKkwbCEZ8nbMDmZxfuyA7zKxMyYW7BPNjeYoU4zRAUSJa9YqkDp2reKhkf4hzhExEzAoZxg3XTvW4a8jS9MfLSTJHx",
     "RprvQnkgsDqQ9qbjPugLWCnkaTFW16x6wm3ibSzNMjaiQ2SZdJrEqCLJFfkWZs4z5StPZkzWXVBUjMVNF8aYCqYi6mmTU5u9YJyD9XMZZe72SBK",
     1)
    ("RpubM4Z1gkME9rTDi1RwftUKuY8Ttff6TQgqH7Qq1BefGFKzAw3YgFBFhNTNFxfa6SqqRvgMsVjZLsxtnnxFs9R84uRadofmic1LfCpJujNJ9v4",
     "RprvQqZfHEpLKUtvVXMUZrwKYQBjLdpc3wxyutVECoF3huo1J8iQ8hs19a8tQfGc7A65siMDGnFs8uAaZqMhFj567FakbrRxPQwbdKnJ3NNaP7t",
     0xFFFFFFFE)
    ("RpubM5j3biHamFQvzxfYQNHsH3peoQ8TWPKLJp8iXuM571bEdHNUmv7GDtpTtco5HpNHPNKzfzoGPVHkSS7eZ2XdnG82uhzGGu6kXRttSi1Mfqq",
     "RprvQrjhCCkgvsrdnUb5JLkruusvFNHy6vbUwbD7jWwTYg4FkV3LENo1g6Vz3MzzjaUNRHduac2rXGkANxT4mfyao6FvRnyGXcyDxunp75xjcfL",
     2)
    ("RpubM765Z9W6HRjAkDrS8SRZFoCdCTfZkiEQxykbwghZjoSphUi3wZ32QTmTy1sMRPiyuRYDwvJgHCJjvsB9P8DY6WycYspMDGPVCj657JmWq4e",
     "RprvQt6j9dyCT4AsXjmy2QtYtfFteRq5MFWZbkq19JHxBTuqpgNuQ1imrfSz7mfztbZSTbVdsMffyNarRWLaVzLor4zeEeUmb36wfH8NBjEKYSh",
     0);

TestVector test3 =
  TestVector("4b381541583be4423346c643850da4b320e46a87ae3d2a4e6da11eba819cd4acba45d239319ac14f863b8d5ab5a0d0c64d2e8a1e7d1457df2e5a3c51c73235be")
    ("RpubLwKEkQep8J9quKQVaPT2cSNBg59XrdGs2grdUD5fVuRzL5jDqj88PpwfiJoQaM7f1zZxLnfyQ8DMKU388tr5AAVuMe1QyYcaXHGnuj1YWuR",
     "RprvQiKtLu7vHvbYgqL2UMv2FJRT83K3TAZ1fTw2fpg3wZu1THQ5JBosr2dBs13Nf9YQLa6YRPGD9cJqp2pG9caxNifkZTpPakRBX3mq5xPLWs1",
      0x80000000)
    ("RpubLygSVNUwofXC6rVtoXnXfh7rNRkv1UgmSB6aHSmWSDMMb6rgRDtzUHjP22dvJhiQDN4o7kRiF5QqwvyU58nFjQmr2jxJXQ7P1TdhaD8KTje",
     "RprvQkh65rx3yHxttNRRhWFXJZB7pPvRc1xv4xAyV4MtsspNiJXXsgajvVQuAmPj16sKnijxSL45oLwJTaTQiqAi8UsNzbjSKugze4jV3Mci2pJ",
      0);

TestVector test4 =
  TestVector("3ddd5602285899a946114506157c7997e5444528f3003f6134712147db19b678")
    ("RpubLwKEkQep8J9qwNv4R7oqRBq5JJjhmsgcGpZ2qwmFNSGgAyYZ3ditc3VmQS45bnhibXhWVTuALtz68LpFZ6rzF2Mp84JVXraPRsx1zZFgu9T",
     "RprvQiKtLu7vHvbYitqbK6Gq43tLkGuDNQxkubdS3ZMdp6jhJBDQW6Qe4FBHZAKVfswav34AXa9M5wWcT3SYohqsTYL94hgRddJqoBdyr7AftVu",
     0x80000000)
    ("RpubLzUM8nmUW4GHaFwC3SjcRavqkEcyVBDA28AhBuwE1tLefWbfby9ck6B7a2KqdR4r1dTsSWHmwpvLfGWKFtKPLLQrANjTQffmUgW4nyfyfmg",
     "RprvQmUzjHEafghzMmriwRCc4Sz7CCnV5iVJeuF6PXXcTYofniGX4RqNCHrdiiEjih7wt25c49KaQPchPhdeR5WWUBD4v5z6qYkqnSfnaxpRxa9",
     0x80000001)
    ("RpubM2c2nnAV1nJtFQnqBieWXTWgvAo3z6uxg4DWxfTRg5S6SbvBUTdKyD8zTy6NUbhXbR5ELHDtQHGKdkqDiV8Y3dMDWAaWNQ9iM6rxrYw4bNa",
     "RprvQocgPGdbBQkb2viN5h7WAKZxN8xZaeC7JqHvAH3p7ju7Zob2vvK5RQpWcgCpn69mxnUiEk9YB2ia6fTMp1TdkZgJARh7wb1Ae8DUgaJkA97",
     0);

const std::vector<std::string> TEST5 = {
    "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",
};

void RunTest(const TestVector& test)
{
    std::vector<std::byte> seed{ParseHex<std::byte>(test.strHexMaster)};
    CExtKey key;
    CExtPubKey pubkey;
    key.SetSeed(seed);
    pubkey = key.Neuter();
    for (const TestDerivation &derive : test.vDerive) {
        unsigned char data[74];
        key.Encode(data);
        pubkey.Encode(data);

        // Test private key
        BOOST_CHECK(EncodeExtKey(key) == derive.prv);
        BOOST_CHECK(DecodeExtKey(derive.prv) == key); //ensure a base58 decoded key also matches

        // Test public key
        BOOST_CHECK(EncodeExtPubKey(pubkey) == derive.pub);
        BOOST_CHECK(DecodeExtPubKey(derive.pub) == pubkey); //ensure a base58 decoded pubkey also matches

        // Derive new keys
        CExtKey keyNew;
        BOOST_CHECK(key.Derive(keyNew, derive.nChild));
        CExtPubKey pubkeyNew = keyNew.Neuter();
        if (!(derive.nChild & 0x80000000)) {
            // Compare with public derivation
            CExtPubKey pubkeyNew2;
            BOOST_CHECK(pubkey.Derive(pubkeyNew2, derive.nChild));
            BOOST_CHECK(pubkeyNew == pubkeyNew2);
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
    BOOST_CHECK(key_parent.nDepth == 255 && pubkey_parent.nDepth == 255);
    BOOST_CHECK(!key_parent.Derive(key_child, 0));
    BOOST_CHECK(!pubkey_parent.Derive(pubkey_child, 0));
}

BOOST_AUTO_TEST_SUITE_END()
