#!/usr/bin/env python3
# Copyright (c) 2016-present The Bitcoin Core developers
# Distributed under the MIT software license, see the accompanying
# file COPYING or http://www.opensource.org/licenses/mit-license.php.
"""Test Hierarchical Deterministic wallet function."""

import shutil

from test_framework.blocktools import COINBASE_MATURITY
from test_framework.descriptors import descsum_create
from test_framework.test_framework import BitcoinTestFramework
from test_framework.util import (
    assert_equal,
    wallet_importprivkey,
    assert_raises_rpc_error,
)


class WalletHDTest(BitcoinTestFramework):
    def set_test_params(self):
        self.setup_clean_chain = True
        self.num_nodes = 2
        self.noban_tx_relay = True  # faster tx relay

    def skip_test_if_missing_module(self):
        self.skip_if_no_wallet()

    def test_addhdkey(self):
        self.log.info("Test addhdkey")
        def_wallet = self.nodes[0].get_wallet_rpc(self.default_wallet_name)
        self.nodes[0].createwallet("hdkey")
        wallet = self.nodes[0].get_wallet_rpc("hdkey")

        assert_equal(len(wallet.gethdkeys()), 1)

        wallet.addhdkey()
        xpub_info = wallet.gethdkeys()
        assert_equal(len(xpub_info), 2)
        for x in xpub_info:
            if len(x["descriptors"]) == 1 and x["descriptors"][0]["desc"].startswith("unused("):
                break
        else:
            assert False, "Did not find HD key with no descriptors"

        imp_xpub_info = def_wallet.gethdkeys(private=True)[0]
        imp_xpub = imp_xpub_info["xpub"]
        imp_xprv = imp_xpub_info["xprv"]

        for xpub in [imp_xpub, f" {imp_xpub} "]:
            assert_raises_rpc_error(-5, "Extended public key (xpub) provided, but extended private key (xprv) is required", wallet.addhdkey, xpub)
        assert_raises_rpc_error(-5, "Could not parse HD key", wallet.addhdkey, "not_an_extended_key")
        assert_raises_rpc_error(-8, "bip39_passphrase requires a BIP 39 mnemonic", wallet.addhdkey, imp_xprv, "")
        add_res = wallet.addhdkey(imp_xprv)
        expected_unused_desc = descsum_create(f"unused({imp_xpub})")
        assert_equal(add_res["xpub"], imp_xpub)
        xpub_info = wallet.gethdkeys()
        assert_equal(len(xpub_info), 3)
        for x in xpub_info:
            if x["xpub"] == imp_xpub:
                assert_equal(len(x["descriptors"]), 1)
                assert_equal(x["descriptors"][0]["desc"], expected_unused_desc)
                break
        else:
            assert False, "Added HD key was not found in wallet"

        for d in wallet.listdescriptors()["descriptors"]:
            if d["desc"] == expected_unused_desc:
                assert_equal(d["active"], False)
                break
        else:
            assert False, "Added HD key's descriptor was not found in wallet"

        assert_raises_rpc_error(-4, "HD key already exists", wallet.addhdkey, f" {imp_xprv} ")

    def test_addhdkey_noprivs(self):
        self.log.info("Test addhdkey is not available for wallets without privkeys")
        self.nodes[0].createwallet("hdkey_noprivs", disable_private_keys=True)
        wallet = self.nodes[0].get_wallet_rpc("hdkey_noprivs")
        assert_raises_rpc_error(-4, "addhdkey is not available for wallets without private keys", wallet.addhdkey)

    def test_addhdkey_locked(self):
        self.log.info("Test addhdkey requires an unlocked wallet")
        self.nodes[0].createwallet(wallet_name="hdkey_locked", passphrase="passphrase")
        wallet = self.nodes[0].get_wallet_rpc("hdkey_locked")
        wallet.walletlock()
        assert_raises_rpc_error(-13, "Please enter the wallet passphrase with walletpassphrase first", wallet.addhdkey)
        # Once unlocked, adding an HD key succeeds
        wallet.walletpassphrase("passphrase", 100)
        add_res = wallet.addhdkey()
        assert "xpub" in add_res

    def test_addhdkey_mnemonic(self, address, txid):
        self.log.info("Test addhdkey with a BIP 39 mnemonic")
        mnemonic = "abandon " * 11 + "about"
        node = self.nodes[0]
        error = "BIP 39 mnemonic import requires an encrypted wallet with no keys or descriptors"
        node.createwallet("unencrypted", blank=True)
        unencrypted = node.get_wallet_rpc("unencrypted")
        assert_raises_rpc_error(-4, error, unencrypted.addhdkey, mnemonic)
        assert_equal(unencrypted.gethdkeys(), [])

        node.createwallet("mnemonic", blank=True, passphrase="wallet password")
        wallet = node.get_wallet_rpc("mnemonic")
        assert_raises_rpc_error(-13, "Please enter the wallet passphrase with walletpassphrase first", wallet.addhdkey, mnemonic)
        wallet.walletpassphrase("wallet password", 600)

        # Valid BIP 39 checksums for all-zero entropy at the unsupported lengths.
        for count, last in [(15, "address"), (18, "agent"), (21, "admit")]:
            assert_raises_rpc_error(-5, "BIP 39 mnemonic must have 12 or 24 words", wallet.addhdkey, "abandon " * (count - 1) + last)
        assert_raises_rpc_error(-5, "BIP 39 mnemonic must have", wallet.addhdkey, mnemonic + " ")
        assert_raises_rpc_error(-5, "BIP 39 mnemonic checksum mismatch", wallet.addhdkey, mnemonic.replace("about", "abandon"))
        assert_raises_rpc_error(-8, "bip39_passphrase requires a BIP 39 mnemonic", wallet.addhdkey, bip39_passphrase="TREZOR")
        assert_equal(wallet.gethdkeys(), [])

        xpub = wallet.addhdkey(mnemonic)["xpub"]
        # Even an unused key makes this wallet unsuitable for a second mnemonic.
        passphrase = "correct=horse"
        assert_raises_rpc_error(-4, error, wallet.addhdkey, mnemonic, passphrase)
        assert_equal([key["xpub"] for key in wallet.gethdkeys()], [xpub])

        wallet.createwalletdescriptor("bech32", hdkey=xpub)
        assert_equal(wallet.getnewaddress(address_type="bech32"), address)
        assert_equal(wallet.getrawchangeaddress(), "bcrt1q9u62588spffmq4dzjxsr5l297znf3z6jkgnhsw")
        assert_equal(wallet.getbalance(), 0)
        wallet.rescanblockchain()
        assert_equal(wallet.gettransaction(txid)["amount"], 1)

        mnemonic = "abandon " * 23 + "art"
        node.createwallet("mnemonic_passphrase", blank=True, passphrase="wallet password")
        other = node.get_wallet_rpc("mnemonic_passphrase")
        other.walletpassphrase("wallet password", 600)
        if self.is_cli_compiled():
            cli = node.cli("-rpcwallet=mnemonic_passphrase", "-named", "-stdin", input=f"{mnemonic}\n{passphrase}\n")
            xpub = cli.addhdkey()["xpub"]
        else:
            xpub = other.addhdkey(mnemonic, passphrase)["xpub"]
        other.createwalletdescriptor("bech32", hdkey=xpub)
        assert_raises_rpc_error(-4, error, other.addhdkey, mnemonic)
        assert_equal(other.getnewaddress(address_type="bech32"), "bcrt1qt9t52rljgnerurv6k49p20sl4cm2tvcxvspk3p")

    def test_createmnemonic(self):
        self.log.info("Test createmnemonic")
        node = self.nodes[0]
        # Shorten and extend SeedSigner's 99-roll example. The expected words come from Coldcard's rolls12.py and rolls.py.
        rolls = "655152231316521321611331544441236164664431121534415633526456254462245546236542364246312613322234612"
        assert_equal(node.createmnemonic(rolls[:98]), {"mnemonic": "wear patrol health hour census cabin report program cigar crowd normal assist"})
        assert_equal(node.createmnemonic(rolls + "6"), {"mnemonic": "pass arrest shaft flee payment chief ski destroy define afraid typical expect empty undo gospel age vast brush reason fiscal ring vehicle know bonus"})

        for invalid in ["", rolls[:49], rolls + "66"]:
            assert_raises_rpc_error(-8, f"Expected 50 to 100 dice rolls, got {len(invalid)} characters", node.createmnemonic, invalid)
        for invalid in ["0" * 50, "7" * 99, rolls[:49] + " "]:
            assert_raises_rpc_error(-8, "Dice rolls must contain only digits from 1 to 6", node.createmnemonic, invalid)

        # Changing the last roll raises chi-square from 59.8 to 60 without changing the most frequent face.
        skewed = "1" * 16 + "2" * 7 + "3" * 6 + "4" * 6 + "5" * 6 + "6" * 2 + "1" * 16
        node.createmnemonic(skewed + "3")
        for uneven in ["6" * 50, skewed + "2"]:
            assert_raises_rpc_error(-8, "Dice rolls are unusually uneven. Start over with a fresh set of rolls.", node.createmnemonic, uneven)

        # With 21 sixes, the last two sequences of 20 rolls overlap.
        node.createmnemonic(rolls[:30] + "6" * 20)
        for repeated in ["123456" * 8 + "12", rolls[:50] + rolls[10:30], rolls[:30] + "6" * 21]:
            assert_raises_rpc_error(-8, "A sequence of 20 dice rolls repeats. Start over with a fresh set of rolls.", node.createmnemonic, repeated)

    def run_test(self):
        # Make sure we use hd, keep masterkeyid
        hd_fingerprint = self.nodes[1].getaddressinfo(self.nodes[1].getnewaddress())['hdmasterfingerprint']
        assert_equal(len(hd_fingerprint), 8)

        # create an internal key
        change_addr = self.nodes[1].getrawchangeaddress()
        change_addrV = self.nodes[1].getaddressinfo(change_addr)
        assert_equal(change_addrV["hdkeypath"], "m/84h/1h/0h/1/0")

        # Import a non-HD private key in the HD wallet
        non_hd_add = 'bcrt1qmevj8zfx0wdvp05cqwkmr6mxkfx60yezwjksmt'
        non_hd_key = 'cS9umN9w6cDMuRVYdbkfE4c7YUFLJRoXMfhQ569uY4odiQbVN8Rt'
        wallet_importprivkey(self.nodes[1], non_hd_key, "now")

        # This should be enough to keep the master key and the non-HD key
        self.nodes[1].backupwallet(self.nodes[1].datadir_path / "hd.bak")

        # Derive some HD addresses and remember the last
        # Also send funds to each add
        self.generate(self.nodes[0], COINBASE_MATURITY + 1)
        hd_add = None
        NUM_HD_ADDS = 10
        for i in range(1, NUM_HD_ADDS + 1):
            hd_add = self.nodes[1].getnewaddress()
            hd_info = self.nodes[1].getaddressinfo(hd_add)
            assert_equal(hd_info["hdkeypath"], "m/84h/1h/0h/0/" + str(i))
            assert_equal(hd_info["hdmasterfingerprint"], hd_fingerprint)
            self.nodes[0].sendtoaddress(hd_add, 1)
            self.generate(self.nodes[0], 1)
        self.nodes[0].sendtoaddress(non_hd_add, 1)
        self.generate(self.nodes[0], 1)

        # create an internal key (again)
        change_addr = self.nodes[1].getrawchangeaddress()
        change_addrV = self.nodes[1].getaddressinfo(change_addr)
        assert_equal(change_addrV["hdkeypath"], "m/84h/1h/0h/1/1")

        self.sync_all()
        assert_equal(self.nodes[1].getbalance(), NUM_HD_ADDS + 1)

        self.log.info("Restore backup ...")
        self.stop_node(1)
        # we need to delete the complete chain directory
        # otherwise node1 would auto-recover all funds in flag the keypool keys as used
        self.cleanup_folder(self.nodes[1].blocks_path)
        self.cleanup_folder(self.nodes[1].chain_path / "chainstate")
        shutil.copyfile(
            self.nodes[1].datadir_path / "hd.bak",
            self.nodes[1].wallets_path / self.default_wallet_name / self.wallet_data_filename
        )
        self.start_node(1)

        # Assert that derivation is deterministic
        hd_add_2 = None
        for i in range(1, NUM_HD_ADDS + 1):
            hd_add_2 = self.nodes[1].getnewaddress()
            hd_info_2 = self.nodes[1].getaddressinfo(hd_add_2)
            assert_equal(hd_info_2["hdkeypath"], "m/84h/1h/0h/0/" + str(i))
            assert_equal(hd_info_2["hdmasterfingerprint"], hd_fingerprint)
        assert_equal(hd_add, hd_add_2)
        self.connect_nodes(0, 1)
        self.sync_all()

        # Needs rescan
        self.nodes[1].rescanblockchain()
        assert_equal(self.nodes[1].getbalance(), NUM_HD_ADDS + 1)

        # Try a RPC based rescan
        self.stop_node(1)
        self.cleanup_folder(self.nodes[1].blocks_path)
        self.cleanup_folder(self.nodes[1].chain_path / "chainstate")
        shutil.copyfile(
            self.nodes[1].datadir_path / "hd.bak",
            self.nodes[1].wallets_path / self.default_wallet_name / self.wallet_data_filename
        )
        self.start_node(1)
        self.connect_nodes(0, 1)
        self.sync_all()
        # Wallet automatically scans blocks older than key on startup
        assert_equal(self.nodes[1].getbalance(), NUM_HD_ADDS + 1)
        out = self.nodes[1].rescanblockchain(0, 1)
        assert_equal(out['start_height'], 0)
        assert_equal(out['stop_height'], 1)
        out = self.nodes[1].rescanblockchain()
        assert_equal(out['start_height'], 0)
        assert_equal(out['stop_height'], self.nodes[1].getblockcount())
        assert_equal(self.nodes[1].getbalance(), NUM_HD_ADDS + 1)

        # Check that change uses the internal chain, then recover the payment from the mnemonic.
        mnemonic_address = "bcrt1q6rz28mcfaxtmd6v789l9rrlrusdprr9pz3cppk"
        txid = self.nodes[1].sendtoaddress(mnemonic_address, 1)
        outs = self.nodes[1].gettransaction(txid=txid, verbose=True)['decoded']['vout']
        keypath = ""
        for out in outs:
            if out['value'] != 1:
                keypath = self.nodes[1].getaddressinfo(out['scriptPubKey']['address'])['hdkeypath']

        assert_equal(keypath[0:14], "m/84h/1h/0h/1/")

        self.generate(self.nodes[1], 1)
        self.test_addhdkey_mnemonic(mnemonic_address, txid)
        self.test_addhdkey()
        self.test_addhdkey_noprivs()
        self.test_addhdkey_locked()
        self.test_createmnemonic()

if __name__ == '__main__':
    WalletHDTest(__file__).main()
