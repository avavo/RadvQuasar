# BC7 ASTC 8×8 opt-in — 19 October 2026

[Source identity](source.json), [behavior and limits](../../../docs/investigations/bc7-astc8-option-20261019.md),
[device and independent decoder evidence](../../../docs/reports/bc7-astc8-20261019/README.md).

Derived from port-policy r7. `QUASAR_BC7_ASTC_8X8=1` enables a separate native
ASTC 8×8 sampled plane for BC7 UNORM/sRGB on supported 940 images. Default 0.
Original BC7 blocks remain, partial regions are expanded to whole ASTC blocks,
and mutable views preserve the footprint. This is a lossy experimental encoder.
Default cache identity/program indices are retained; opt-in gets a separate UUID.
This source candidate is separate from the delivered MM Memory r2 package.
