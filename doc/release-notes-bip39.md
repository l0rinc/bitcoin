Wallet
------

- To [set up a new wallet](https://github.com/bitcoin/bitcoin/blob/master/doc/managing-wallets.md#17-setting-up-a-new-wallet-from-bip-39-words),
  `addhdkey` now accepts 12 or 24 English BIP 39 words and an optional ASCII
  passphrase. The wallet must be encrypted and have no keys or descriptors.
  Only the derived HD key is stored. Past payments are not scanned.
