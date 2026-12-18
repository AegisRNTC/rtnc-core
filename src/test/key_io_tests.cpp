// Copyright (c) 2011-2022 The Bitcoin Core developers
// Distributed under the MIT software license, see the accompanying
// file COPYING or http://www.opensource.org/licenses/mit-license.php.

#include <test/data/key_io_invalid.json.h>
#include <test/data/key_io_valid.json.h>

#include <base58.h>
#include <key.h>
#include <key_io.h>
#include <script/script.h>
#include <test/util/json.h>
#include <test/util/setup_common.h>
#include <univalue.h>
#include <util/chaintype.h>
#include <util/strencodings.h>

#include <boost/test/unit_test.hpp>

#include <algorithm>

BOOST_FIXTURE_TEST_SUITE(key_io_tests, BasicTestingSetup)

// Goal: check that parsed keys match test payload
BOOST_AUTO_TEST_CASE(key_io_valid_parse)
{
    UniValue tests = read_json(json_tests::key_io_valid);
    CKey privkey;
    CTxDestination destination;
    SelectParams(ChainType::MAIN);

    for (unsigned int idx = 0; idx < tests.size(); idx++) {
        const UniValue& test = tests[idx];
        std::string strTest = test.write();
        if (test.size() < 3) { // Allow for extra stuff (useful for comments)
            BOOST_ERROR("Bad test: " << strTest);
            continue;
        }
        std::string exp_base58string = test[0].get_str();
        const std::vector<std::byte> exp_payload{ParseHex<std::byte>(test[1].get_str())};
        const UniValue &metadata = test[2].get_obj();
        bool isPrivkey = metadata.find_value("isPrivkey").get_bool();
        SelectParams(ChainTypeFromString(metadata.find_value("chain").get_str()).value());
        bool try_case_flip = metadata.find_value("tryCaseFlip").isNull() ? false : metadata.find_value("tryCaseFlip").get_bool();
        if (isPrivkey) {
            bool isCompressed = metadata.find_value("isCompressed").get_bool();
            // Must be valid private key
            privkey = DecodeSecret(exp_base58string);
            BOOST_CHECK_MESSAGE(privkey.IsValid(), "!IsValid:" + strTest);
            BOOST_CHECK_MESSAGE(privkey.IsCompressed() == isCompressed, "compressed mismatch:" + strTest);
            BOOST_CHECK_MESSAGE(std::ranges::equal(privkey, exp_payload), "key mismatch:" + strTest);

            // Private key must be invalid public key
            destination = DecodeDestination(exp_base58string);
            BOOST_CHECK_MESSAGE(!IsValidDestination(destination), "IsValid privkey as pubkey:" + strTest);
        } else {
            // Must be valid public key
            destination = DecodeDestination(exp_base58string);
            CScript script = GetScriptForDestination(destination);
            BOOST_CHECK_MESSAGE(IsValidDestination(destination), "!IsValid:" + strTest);
            BOOST_CHECK_EQUAL(HexStr(script), HexStr(exp_payload));

            // Try flipped case version
            for (char& c : exp_base58string) {
                if (c >= 'a' && c <= 'z') {
                    c = (c - 'a') + 'A';
                } else if (c >= 'A' && c <= 'Z') {
                    c = (c - 'A') + 'a';
                }
            }
            destination = DecodeDestination(exp_base58string);
            BOOST_CHECK_MESSAGE(IsValidDestination(destination) == try_case_flip, "!IsValid case flipped:" + strTest);
            if (IsValidDestination(destination)) {
                script = GetScriptForDestination(destination);
                BOOST_CHECK_EQUAL(HexStr(script), HexStr(exp_payload));
            }

            // Public key must be invalid private key
            privkey = DecodeSecret(exp_base58string);
            BOOST_CHECK_MESSAGE(!privkey.IsValid(), "IsValid pubkey as privkey:" + strTest);
        }
    }
}

// Goal: check that generated keys match test vectors
BOOST_AUTO_TEST_CASE(key_io_valid_gen)
{
    UniValue tests = read_json(json_tests::key_io_valid);

    for (unsigned int idx = 0; idx < tests.size(); idx++) {
        const UniValue& test = tests[idx];
        std::string strTest = test.write();
        if (test.size() < 3) // Allow for extra stuff (useful for comments)
        {
            BOOST_ERROR("Bad test: " << strTest);
            continue;
        }
        std::string exp_base58string = test[0].get_str();
        std::vector<unsigned char> exp_payload = ParseHex(test[1].get_str());
        const UniValue &metadata = test[2].get_obj();
        bool isPrivkey = metadata.find_value("isPrivkey").get_bool();
        SelectParams(ChainTypeFromString(metadata.find_value("chain").get_str()).value());
        if (isPrivkey) {
            bool isCompressed = metadata.find_value("isCompressed").get_bool();
            CKey key;
            key.Set(exp_payload.begin(), exp_payload.end(), isCompressed);
            assert(key.IsValid());
            BOOST_CHECK_MESSAGE(EncodeSecret(key) == exp_base58string, "result mismatch: " + strTest);
        } else {
            CTxDestination dest;
            CScript exp_script(exp_payload.begin(), exp_payload.end());
            BOOST_CHECK(ExtractDestination(exp_script, dest));
            std::string address = EncodeDestination(dest);

            BOOST_CHECK_EQUAL(address, exp_base58string);
        }
    }

    SelectParams(ChainType::MAIN);
}


// Goal: check that base58 parsing code is robust against a variety of corrupted data
BOOST_AUTO_TEST_CASE(key_io_invalid)
{
    UniValue tests = read_json(json_tests::key_io_invalid); // Negative testcases
    CKey privkey;
    CTxDestination destination;

    for (unsigned int idx = 0; idx < tests.size(); idx++) {
        const UniValue& test = tests[idx];
        std::string strTest = test.write();
        if (test.size() < 1) // Allow for extra stuff (useful for comments)
        {
            BOOST_ERROR("Bad test: " << strTest);
            continue;
        }
        std::string exp_base58string = test[0].get_str();

        // must be invalid as public and as private key
        for (const auto& chain : {ChainType::MAIN, ChainType::TESTNET, ChainType::TESTNET4, ChainType::SIGNET, ChainType::REGTEST}) {
            SelectParams(chain);
            destination = DecodeDestination(exp_base58string);
            BOOST_CHECK_MESSAGE(!IsValidDestination(destination), "IsValid pubkey in mainnet:" + strTest);
            privkey = DecodeSecret(exp_base58string);
            BOOST_CHECK_MESSAGE(!privkey.IsValid(), "IsValid privkey in mainnet:" + strTest);
        }
    }
}


// RTNC-specific address and key serialization regression.
BOOST_AUTO_TEST_CASE(rtnc_network_separation)
{
    struct Network {
        ChainType chain;
        const char* hrp;
        const char* pkh;
        const char* sh;
        const char* wif;
        const char* extpub;
        const char* extprv;
    };

    const Network networks[] = {
        {ChainType::MAIN, "rtnc", "0dc5", "0dc2", "5280", "02042a35", "020425fb"},
        {ChainType::TESTNET, "rtnct", "1cf3", "1cf6", "5281", "040d61bb", "040d5a57"},
        {ChainType::TESTNET4, "rtnct4", "15a2", "15a4", "5282", "03fc2cd7", "03fc2572"},
        {ChainType::SIGNET, "rtncs", "1c63", "1c66", "5283", "040d05f6", "040cfe92"},
        {ChainType::REGTEST, "rtncr", "1bd3", "1bd6", "5284", "040caa32", "040ca2cd"},
    };

    const auto hash = ParseHex("11223344556677889900aabbccddeeff00112233");
    const auto secret = ParseHex(std::string(63, '0') + "1");

    const auto serialized = [](const char* prefix,
                               const std::vector<unsigned char>& payload) {
        auto data = ParseHex(prefix);
        data.insert(data.end(), payload.begin(), payload.end());
        return EncodeBase58Check(data);
    };

    std::vector<unsigned char> metadata(9, 0);

    for (unsigned int i = 0; i < 32; ++i) {
        metadata.push_back(static_cast<unsigned char>(i));
    }

    auto pub_payload = metadata;
    const auto pubkey = ParseHex(
        "0279be667ef9dcbbac55a06295ce870b07029"
        "bfcdb2dce28d959f2815b16f81798");

    pub_payload.insert(pub_payload.end(), pubkey.begin(), pubkey.end());

    auto prv_payload = metadata;
    prv_payload.push_back(0);
    prv_payload.insert(prv_payload.end(), secret.begin(), secret.end());

    const std::string scripts[] = {
        "76a91411223344556677889900aabbccddeeff0011223388ac",
        "a91411223344556677889900aabbccddeeff0011223387",
        "001411223344556677889900aabbccddeeff00112233",
        "0020" + std::string(64, '1'),
        "5120" + std::string(64, '2'),
    };

    for (const auto& network : networks) {
        SelectParams(network.chain);

        BOOST_CHECK_EQUAL(Params().Bech32HRP(), network.hrp);

        // Legacy, P2SH, native SegWit, P2WSH and Taproot.
        for (size_t i = 0; i < 5; ++i) {
            SelectParams(network.chain);

            const auto raw = ParseHex(scripts[i]);
            const CScript script(raw.begin(), raw.end());
            CTxDestination destination;

            BOOST_REQUIRE(ExtractDestination(script, destination));

            const auto address = EncodeDestination(destination);

            BOOST_REQUIRE(!address.empty());

            if (i == 0) {
                BOOST_CHECK_EQUAL(address, serialized(network.pkh, hash));
            } else if (i == 1) {
                BOOST_CHECK_EQUAL(address, serialized(network.sh, hash));
            } else {
                const std::string expected_prefix =
                    std::string(network.hrp) + (i == 4 ? "1p" : "1q");

                BOOST_CHECK(address.starts_with(expected_prefix));
            }

            for (const auto& candidate : networks) {
                SelectParams(candidate.chain);

                const auto decoded = DecodeDestination(address);
                const bool same = candidate.chain == network.chain;

                BOOST_CHECK_EQUAL(IsValidDestination(decoded), same);

                if (same) {
                    BOOST_CHECK_EQUAL(
                        HexStr(GetScriptForDestination(decoded)),
                        scripts[i]);
                }
            }
        }

        // Compressed and uncompressed WIF.
        for (const bool compressed : {false, true}) {
            SelectParams(network.chain);

            auto payload = secret;
            if (compressed) {
                payload.push_back(1);
            }

            const auto expected = serialized(network.wif, payload);

            CKey key;
            key.Set(secret.begin(), secret.end(), compressed);

            BOOST_REQUIRE(key.IsValid());
            BOOST_CHECK_EQUAL(EncodeSecret(key), expected);

            for (const auto& candidate : networks) {
                SelectParams(candidate.chain);

                const auto decoded = DecodeSecret(expected);
                const bool same = candidate.chain == network.chain;

                BOOST_CHECK_EQUAL(decoded.IsValid(), same);

                if (same) {
                    BOOST_CHECK_EQUAL(decoded.IsCompressed(), compressed);
                    BOOST_CHECK(std::ranges::equal(
                        decoded,
                        ParseHex<std::byte>(std::string(63, '0') + "1")));
                }
            }
        }

        // Extended public and private keys.
        const auto expected_pub = serialized(network.extpub, pub_payload);
        const auto expected_prv = serialized(network.extprv, prv_payload);

        for (const auto& candidate : networks) {
            SelectParams(candidate.chain);

            const auto decoded_pub = DecodeExtPubKey(expected_pub);
            const auto decoded_prv = DecodeExtKey(expected_prv);
            const bool same = candidate.chain == network.chain;

            BOOST_CHECK_EQUAL(decoded_pub.pubkey.IsValid(), same);
            BOOST_CHECK_EQUAL(decoded_prv.key.IsValid(), same);

            if (same) {
                BOOST_CHECK_EQUAL(EncodeExtPubKey(decoded_pub), expected_pub);
                BOOST_CHECK_EQUAL(EncodeExtKey(decoded_prv), expected_prv);
            }
        }
    }

    // Regression: valid legacy address resembling the Bech32 HRP.
    SelectParams(ChainType::MAIN);

    const auto ambiguous = DecodeDestination(
        "RTnc1W111111111111111111111111aLoGU");

    BOOST_CHECK(IsValidDestination(ambiguous));
    BOOST_CHECK_EQUAL(
        HexStr(GetScriptForDestination(ambiguous)),
        "76a914fe8598e9d69e988fbba87acbc4803f5b84d7acff88ac");

    SelectParams(ChainType::REGTEST);

    BOOST_CHECK(!IsValidDestinationString(
        "RTnc1W111111111111111111111111aLoGU"));

    SelectParams(ChainType::MAIN);
}

BOOST_AUTO_TEST_SUITE_END()
