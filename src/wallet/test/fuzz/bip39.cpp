// Copyright (c) The Bitcoin Core developers
// Distributed under the MIT software license, see the accompanying
// file COPYING or https://opensource.org/license/mit/.

#include <test/fuzz/fuzz.h>
#include <util/expected.h>
#include <wallet/bip39.h>

#include <cassert>
#include <string>

namespace wallet {
FUZZ_TARGET(bip39)
{
    (void)DecodeMnemonic(std::string{buffer.begin(), buffer.end()}, "");

    // Arbitrary text is unlikely to pass the word list and checksum checks.
    if (buffer.size() == 16 || buffer.size() == 32) {
        assert(DecodeMnemonic(EncodeMnemonic(buffer), ""));
    }
}
} // namespace wallet
