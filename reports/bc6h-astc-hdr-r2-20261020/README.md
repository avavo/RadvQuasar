# BC6H ASTC HDR r2 — reviewed synthetic evidence

Encoder correctness passes on host and GPU. Native HDR sampling remains
unvalidated and the candidate descriptor 147 returns zero. This is not
a completed game-texture feature or a driver release.

Files contain structured results only; no game logs, logcat or crash dumps
were collected or published.

- `host.json`: 34,304 Arm-decoded blocks, exact constants, quality and CPU cost.
- `compute.json`: 3,585 GPU records, guards, hashes and temperatures.
- `sampling.json`: bounded descriptor 133/147 diagnostic with LDR/HDR controls.
- `verification.json`: offline identity checks and Arm decoding of 1,961 GPU blocks.

The encoder is not integrated in the production driver, no option is
enabled, and no promise about game stability, RAM use or GPU speed follows
from these tests. See [the investigation](../../docs/investigations/bc6h-astc-hdr-r2-20261020.md).
