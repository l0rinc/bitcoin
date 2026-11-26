Validation
----------

- When `-assumevalid` skips script verification for a block, it now also skips
  BIP68 relative lock-time checks. Use `-assumevalid=0` to fully validate the
  chain during sync.
