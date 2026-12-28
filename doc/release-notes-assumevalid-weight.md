Validation
----------

- When `assumevalid` allows skipping script verification, block acceptance
  skips the full block weight check for those blocks. The node still verifies
  the witness commitment and enforces the stripped block size limit.
  A fresh offline `-reindex` reruns this check on stored blocks.
