# BC6H ASTC HDR r3 evidence

[Implementation and limits](../../docs/investigations/bc6h-astc-hdr-r3-20261020.md).

- `host.json`: independent Arm decode, exact constants, quality metrics,
  source identities and SPIR-V validation.
- `comparison.json`: three alternating r2/r3 process pairs; six output file
  identities agree, including all 34,304 ASTC blocks and 3,585 compute fixtures.
  CPU median 27.2907 → 19.7532 ms, 1.38× speedup in this synthetic workload.
- `compute.json`: current driver and shader/input/output identities, 3,585
  byte-exact GPU records with intact guards and unchanged sampled faults.

Reproduce with `test-bc6-astc-hdr.py`, `compare-bc6-astc-hdr-r3.py`, then the
compute phase of `run-bc7-default-device.py`. The benchmark is CPU-only.
Native HDR texture sampling is not validated or integrated; prior descriptor
tests and quality/signed limitations remain. No game logs were collected.
