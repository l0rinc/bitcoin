// Copyright (c) The Bitcoin Core developers
// Distributed under the MIT software license, see the accompanying
// file COPYING or https://opensource.org/license/mit/.

#ifndef BITCOIN_WALLET_BIP39_H
#define BITCOIN_WALLET_BIP39_H

#include <key.h>
#include <util/expected.h>

#include <span>
#include <string>
#include <string_view>

namespace wallet {
/** Encode 16 or 32 bytes of entropy as a 12- or 24-word English BIP 39 mnemonic. */
std::string EncodeMnemonic(std::span<const unsigned char> entropy);

/** Convert 50 to 100 six-sided die rolls to a mnemonic, or return why the rolls were rejected. */
util::Expected<std::string, std::string> MnemonicFromDice(std::string_view rolls);

/** Derive the BIP 32 master key of a 12- or 24-word English BIP 39 mnemonic. */
util::Expected<CExtKey, std::string> DecodeMnemonic(std::string_view mnemonic, std::string_view passphrase);
} // namespace wallet

#endif // BITCOIN_WALLET_BIP39_H
