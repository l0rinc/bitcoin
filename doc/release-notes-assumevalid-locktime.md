Validation
----------

- When `assumevalid` allows skipping script verification, block acceptance
  skips absolute transaction lock-time checks for those blocks. The node
  still verifies the transaction Merkle root and witness commitment.
  A fresh offline `-reindex` reruns these checks on stored blocks.
