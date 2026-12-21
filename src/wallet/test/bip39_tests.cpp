// Copyright (c) The Bitcoin Core developers
// Distributed under the MIT software license, see the accompanying
// file COPYING or https://opensource.org/license/mit/.

#include <wallet/bip39.h>

#include <crypto/hex_base.h>
#include <hash.h>
#include <key.h>
#include <key_io.h>
#include <span.h>
#include <test/util/setup_common.h>
#include <util/expected.h>
#include <util/strencodings.h>

#include <array>
#include <cstdint>
#include <span>
#include <string>
#include <tuple>
#include <vector>

#include <boost/test/unit_test.hpp>

namespace wallet {
BOOST_FIXTURE_TEST_SUITE(bip39_tests, BasicTestingSetup)

BOOST_AUTO_TEST_CASE(word_list)
{
    // Read every word back through the encoder and compare with the hash of the official english.txt
    HashWriter hasher;
    for (int i{0}; i < 2048; ++i) {
        std::array<unsigned char, 16> entropy{uint8_t(i >> 3), uint8_t(i << 5)};
        const std::string mnemonic{EncodeMnemonic(entropy)};
        hasher << MakeByteSpan(mnemonic.substr(0, mnemonic.find(' ')) + '\n');
    }
    BOOST_CHECK_EQUAL(HexStr(hasher.GetSHA256()), "2f5eed53a4727b4bf8880d8f3f199efc90e58503646d9ff8eff3a2ed3b24dbda");
}

BOOST_AUTO_TEST_CASE(official_vectors)
{
    // https://github.com/trezor/python-mnemonic/blob/master/vectors.json
    for (const auto& [entropy, mnemonic, xprv] : {
             std::tuple{"9e885d952ad362caeb4efe34a8e91bd2",
                        "ozone drill grab fiber curtain grace pudding thank cruise elder eight picnic",
                        "xprv9s21ZrQH143K2oZ9stBYpoaZ2ktHj7jLz7iMqpgg1En8kKFTXJHsjxry1JbKH19YrDTicVwKPehFKTbmaxgVEc5TpHdS1aYhB2s9aFJBeJH"},
             std::tuple{"68a79eaca2324873eacc50cb9c6eca8cc68ea5d936f98787c60c7ebc74e6ce7c",
                        "hamster diagram private dutch cause delay private meat slide toddler razor book happy fancy gospel tennis maple dilemma loan word shrug inflict delay length",
                        "xprv9s21ZrQH143K2XTAhys3pMNcGn261Fi5Ta2Pw8PwaVPhg3D8DWkzWQwjTJfskj8ofb81i9NP2cUNKxwjueJHHMQAnxtivTA75uUFqPFeWzk"},
         }) {
        BOOST_CHECK_EQUAL(EncodeMnemonic(ParseHex(entropy)), mnemonic);
        BOOST_CHECK_EQUAL(EncodeExtKey(DecodeMnemonic(mnemonic, "TREZOR").value()), xprv);
    }
}

BOOST_AUTO_TEST_CASE(invalid_mnemonics)
{
    const auto error{[](const std::string& mnemonic, const std::string& passphrase = "") { return DecodeMnemonic(mnemonic, passphrase).error(); }};
    const std::string nine{"abandon abandon abandon abandon abandon abandon abandon abandon abandon"};
    const std::string eleven{nine + " abandon abandon"};

    for (const auto& mnemonic : {std::string{}, nine, eleven, eleven + "  about", eleven + " about ", nine + " " + nine + " " + nine}) {
        BOOST_CHECK_EQUAL(error(mnemonic), "BIP 39 mnemonic must have 12 or 24 words separated by single spaces");
    }
    BOOST_CHECK_EQUAL(error(eleven + " About"), "BIP 39 mnemonic has a word that is not in the lowercase English word list");
    BOOST_CHECK_EQUAL(error(eleven + " abandon"), "BIP 39 mnemonic checksum mismatch");
    BOOST_CHECK_EQUAL(error(eleven + " about", "caf\xc3\xa9"), "BIP 39 passphrase must be ASCII");
}

BOOST_AUTO_TEST_SUITE_END()
} // namespace wallet
