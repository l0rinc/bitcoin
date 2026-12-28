Wallet
------

- Wallets now scan older blocks as the node syncs for keys imported with
  `addhdkey`. Keep the wallet loaded on a pruned node. If the node prunes
  blocks the wallet still needs to scan, loading the wallet may require
  downloading the blockchain again.
