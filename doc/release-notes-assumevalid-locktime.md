Validation
----------

- When `assumevalid` allows skipping script verification, block acceptance
  skips absolute transaction lock-time checks for those blocks. The node
  still verifies the transaction Merkle root and witness commitment.
  To rerun these checks on existing block files, use `-reindex -assumevalid=0`.
