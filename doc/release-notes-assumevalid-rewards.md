Validation
----------

- Blocks that skip script verification under `assumevalid` also skip
  coinbase maturity, input-value and fee checks, and the coinbase reward
  comparison. The node still checks that every input exists and is unspent.
