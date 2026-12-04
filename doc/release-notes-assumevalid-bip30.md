Validation
----------

- When `assumevalid` covers the known BIP34 activation block, eligible blocks
  through that activation block skip the BIP30 lookups that check for overwrites
  of unspent transaction outputs.
