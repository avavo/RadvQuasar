# Exact-output ASTC encoder optimization — 2026-10-19

Derived from the [r9 profile](../vendored-mesa-port-contract-r9-20261019/source.json).
The immutable [source manifest](source.json) pins 13,041 inputs, with four
production files changed and three host/preparation tools added.

BC5 UNORM→ASTC 4×4 uses palettes and selector histograms directly. Optional
BC7→ASTC 8×8 reuses endpoint/projection calculations and handles solids cheaply.
The recorded host corpus remains bit-exact. Formats, defaults, program indices,
workgroups and barriers are unchanged. Persistent pipeline hashing includes
the embedded SPIR-V; existing cache ABI and option UUID tags are retained.

[Analysis and timings](../../../docs/investigations/astc-optimization-20261019.md)
and [build/evidence](../../../docs/reports/astc-optimization-20261019/README.md).
No ADB or GPU tests were run, as requested. Host timings do not establish GPU
performance. The BC7 option remains experimental and lossy.
