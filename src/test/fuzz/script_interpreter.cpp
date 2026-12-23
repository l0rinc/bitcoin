// Copyright (c) 2020-present The Bitcoin Core developers
// Distributed under the MIT software license, see the accompanying
// file COPYING or http://www.opensource.org/licenses/mit-license.php.

#include <key.h>
#include <primitives/transaction.h>
#include <pubkey.h>
#include <script/interpreter.h>
#include <script/script.h>
#include <script/script_error.h>
#include <script/sigcache.h>
#include <span.h>
#include <test/fuzz/FuzzedDataProvider.h>
#include <test/fuzz/fuzz.h>
#include <test/fuzz/util.h>
#include <test/util/random.h>
#include <test/util/transaction_utils.h>
#include <uint256.h>
#include <util/check.h>

#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

bool CastToBool(const std::vector<unsigned char>& vch);

FUZZ_TARGET(script_interpreter)
{
    FuzzedDataProvider fuzzed_data_provider(buffer.data(), buffer.size());
    {
        const CScript script_code = ConsumeScript(fuzzed_data_provider);
        const std::optional<CMutableTransaction> mtx = ConsumeDeserializable<CMutableTransaction>(fuzzed_data_provider, TX_WITH_WITNESS);
        if (mtx) {
            const CTransaction tx_to{*mtx};
            const unsigned int in = fuzzed_data_provider.ConsumeIntegral<unsigned int>();
            if (in < tx_to.vin.size()) {
                auto n_hash_type = fuzzed_data_provider.ConsumeIntegral<int>();
                auto amount = ConsumeMoney(fuzzed_data_provider);
                auto sigversion = fuzzed_data_provider.PickValueInArray({SigVersion::BASE, SigVersion::WITNESS_V0});
                (void)SignatureHash(script_code, tx_to, in, n_hash_type, amount, sigversion, nullptr);
                const std::optional<CMutableTransaction> mtx_precomputed = ConsumeDeserializable<CMutableTransaction>(fuzzed_data_provider, TX_WITH_WITNESS);
                if (mtx_precomputed) {
                    const CTransaction tx_precomputed{*mtx_precomputed};
                    const PrecomputedTransactionData precomputed_transaction_data{tx_precomputed};
                    n_hash_type = fuzzed_data_provider.ConsumeIntegral<int>();
                    amount = ConsumeMoney(fuzzed_data_provider);
                    sigversion = fuzzed_data_provider.PickValueInArray({SigVersion::BASE, SigVersion::WITNESS_V0});
                    (void)SignatureHash(script_code, tx_to, in, n_hash_type, amount, sigversion, &precomputed_transaction_data);
                }
            }
        }
    }
    {
        (void)CastToBool(ConsumeRandomLengthByteVector(fuzzed_data_provider));
    }
}

/** Differential fuzzing for SignatureHash with and without cache. */
FUZZ_TARGET(sighash_cache)
{
    FuzzedDataProvider provider(buffer.data(), buffer.size());

    // Get inputs to the sighash function that won't change across types.
    const auto scriptcode{ConsumeScript(provider)};
    const auto tx{ConsumeTransaction(provider, std::nullopt)};
    if (tx.vin.empty()) return;
    const auto in_index{provider.ConsumeIntegralInRange<uint32_t>(0, tx.vin.size() - 1)};
    const auto amount{ConsumeMoney(provider)};
    const auto sigversion{(SigVersion)provider.ConsumeIntegralInRange(0, 1)};

    // Check the sighash function will give the same result for 100 fuzzer-generated hash types whether or not a cache is
    // provided. The cache is conserved across types to exercise cache hits.
    SigHashCache sighash_cache{};
    for (int i{0}; i < 100; ++i) {
        const auto hash_type{((i & 2) == 0) ? provider.ConsumeIntegral<int8_t>() : provider.ConsumeIntegral<int32_t>()};
        const auto nocache_res{SignatureHash(scriptcode, tx, in_index, hash_type, amount, sigversion)};
        const auto cache_res{SignatureHash(scriptcode, tx, in_index, hash_type, amount, sigversion, nullptr, &sighash_cache)};
        Assert(nocache_res == cache_res);
    }
}

/** Assert that Tapscript evaluates the same with and without the per-input identical-signature cache. */
FUZZ_TARGET(tapscript_minicache)
{
    SeedRandomStateForTest(SeedRand::ZEROS);
    static const CTransaction credit{BuildCreditingTransaction({})};
    static const CTransaction tx{BuildSpendingTransaction({}, {}, credit)};
    static PrecomputedTransactionData txdata{[] {
        PrecomputedTransactionData data;
        data.Init(tx, {credit.vout[0]}, /*force=*/true);
        return data;
    }()};
    static SignatureCache signature_cache{/*max_size_bytes=*/0};
    const CachingTransactionSignatureChecker cached{&tx, 0, 0, /*storeIn=*/false, signature_cache, txdata};
    const TransactionSignatureChecker reference{&tx, 0, 0, txdata, MissingDataBehavior::ASSERT_FAIL};

    // The script contains the signature, so it can't commit to the leaf hash. Use a zero hash instead.
    ScriptExecutionData initial{};
    initial.m_annex_init = initial.m_tapleaf_hash_init = initial.m_codeseparator_pos_init = initial.m_validation_weight_left_init = true;
    initial.m_codeseparator_pos = 0xFFFFFFFF;

    // The alphabet lets the fuzzer vary either half of the signature, the pubkey or the sighash.
    // Only the three signature opcodes reach the checker. OP_CODESEPARATOR changes the sighash.
    // The other opcodes let the fuzzer choose which stack items reach each check.
    static const std::vector<CScript> alphabet{[&] {
        const ECC_Context ecc_context{};
        CKey key;
        key.Set(uint256::ONE.begin(), uint256::ONE.end(), /*fCompressedIn=*/true);
        uint256 sighash;
        Assert(SignatureHashSchnorr(sighash, initial, tx, 0, SIGHASH_DEFAULT, SigVersion::TAPSCRIPT, txdata, MissingDataBehavior::ASSERT_FAIL));
        std::vector<uint8_t> sig(64);
        Assert(key.SignSchnorr(sighash, sig, /*merkle_root=*/nullptr, /*aux=*/uint256::ZERO));
        const XOnlyPubKey pubkey{key.GetPubKey()};
        Assert(reference.CheckSchnorrSignature(sig, pubkey, SigVersion::TAPSCRIPT, initial));
        auto wrong_r{sig}, wrong_s{sig}, wrong_hashtype{sig};
        wrong_r[0] ^= 1;
        wrong_s.back() ^= 1;
        wrong_hashtype.push_back(SIGHASH_ALL);
        return std::vector<CScript>{
            CScript{} << OP_CHECKSIG, CScript{} << OP_CHECKSIGVERIFY, CScript{} << OP_CHECKSIGADD,
            CScript{} << OP_DUP, CScript{} << OP_2DUP, CScript{} << OP_OVER, CScript{} << OP_SWAP, CScript{} << OP_DROP, CScript{} << OP_ROT, CScript{} << OP_TUCK,
            CScript{} << OP_CODESEPARATOR,
            CScript{} << OP_IF, CScript{} << OP_NOTIF, CScript{} << OP_ELSE, CScript{} << OP_ENDIF,
            CScript{} << OP_0, CScript{} << OP_1,
            CScript{} << ToByteVector(pubkey), CScript{} << std::vector<uint8_t>(32, 0x02),
            CScript{} << sig, CScript{} << wrong_s, CScript{} << wrong_hashtype, CScript{} << wrong_r,
        };
    }()};

    // Pick one operation from the alphabet for each input byte
    CScript script;
    for (const uint8_t b : buffer) {
        const CScript& op{alphabet[b % alphabet.size()]};
        script.insert(script.end(), op.begin(), op.end());
    }

    initial.m_validation_weight_left = script.size() + VALIDATION_WEIGHT_OFFSET;
    const auto eval = [&](const BaseSignatureChecker& checker) {
        auto execdata{initial};
        std::vector<std::vector<uint8_t>> stack;
        ScriptError err;
        const bool ok{EvalScript(stack, script, SCRIPT_VERIFY_TAPROOT, checker, SigVersion::TAPSCRIPT, execdata, &err)};
        return std::tuple{ok, err, std::move(stack), execdata.m_validation_weight_left};
    };
    Assert(eval(cached) == eval(reference));
}
