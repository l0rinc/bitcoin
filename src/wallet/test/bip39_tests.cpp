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

BOOST_AUTO_TEST_CASE(dice_vectors)
{
    // SeedSigner's 12- and 24-word examples.
    // https://github.com/SeedSigner/seedsigner/blob/cffdf248151ed1b7fc1984c5ee3aa198db756e3c/docs/dice_verification.md
    BOOST_CHECK_EQUAL(MnemonicFromDice("65515223131652132161133154444123616466443112153441").value(),
                      "hole luggage safe present express tragic orbit shed switch metal identify path");
    BOOST_CHECK_EQUAL(MnemonicFromDice("655152231316521321611331544441236164664431121534415633526456254462245546236542364246312613322234612").value(),
                      "eyebrow obvious such suggest poet seven breeze blame virtual frown dynamic donor harsh pigeon express broccoli easy apology scatter force recipe shadow claim radio");

    // Krux's GOOD_ROLLS_SEQUENCE converted from zero-based button indices to die faces. Words from Coldcard's rolls12.py.
    // https://github.com/selfcustody/krux/blob/eeef77de16c8f811e1f19595039cbcc135d624a2/tests/pages/new_mnemonic/test_dice_rolls.py
    BOOST_CHECK_EQUAL(MnemonicFromDice("25631435566616343636163254164521414665325265631441").value(),
                      "inside eternal distance peanut paddle glimpse giraffe fragile deposit special keen nest");

    // Coldcard Q, Coldcard MK4 and SeedSigner, verified by Andreas Schjønhaug.
    // https://schjonhaug.dev/articles/why-dice-only-coldcard-seeds-were-unaffected-by-the-rng-bug/
    BOOST_CHECK_EQUAL(MnemonicFromDice("133363436436436415622614221225242212144161454643266122155666664444633643543353132626522332412313253").value(),
                      "wrist tired novel fetch woman whisper jealous black average crawl task helmet negative wrong foster dry chronic ordinary chase typical recipe sunset draw victory");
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
