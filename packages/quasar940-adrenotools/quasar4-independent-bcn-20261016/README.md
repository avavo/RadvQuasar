# Quasar v0.4.2 — independent BCn controller

Experimental Android arm64 driver for Xclipse 940. Base: vendored Mesa
26.3.0-devel `3c51dc0c`; cache ABI v10. This revision replaces the remaining
legacy BCn controller/encoders and repairs RGB and buffer-to-PVRTC uploads.
Exact decoded storage is selected by default.

Driver SHA-256:
`2d430bd503ba9bf63779f27fd452f2b864d799f43e9ff59887b41ee83390f490`.

[Regression evidence](../../../data/devices/SM-S926B/2026-10-15-independent-bcn/README.md)
includes 558 candidate seeded cases paired with v0.3.1 (1,116 executions total),
151 standard native controls, 145 broader cases with explicit queries/skips,
52 matching raster readback pairs, and 40 CPU-reference material pairs.
A fresh build reproduces the tested code/data. Games and full CTS remain open.

Optional compressed carriers remain lossy and off by default. Their worst-case
quality differs from v0.4.1; see the [measured limits](../../../docs/investigations/independent-bcn-regression-20261016.md).
This is not a clean-room or exclusive port-authorship claim. Required notices
and source history remain in the package and repository.

## Installation

Import `Quasar-v0.4.2-independent-bcn.zip` in the launcher's custom-driver loader
and select it for the desired container. The ZIP contains `meta.json`,
`vulkan.quasar.so`, and third-party notices. It does not modify the Android
system driver or the Faux application. Copying it to Download does not change
which driver the launcher selects.

`package-validation.json` records the ZIP hash and validation identity.
The local source/evidence ZIP contains pinned source and public records;
raw device captures are excluded.

Delivered to Android Download on 2026-10-16; transfer SHA-256 verified:
`b7d6258635a477784d1c29682f99aa9a0cec92326d7d426e4bead099036bed4f`.
The launcher selection was preserved. [Receipt](../../../data/devices/SM-S926B/2026-10-15-independent-bcn/public/delivery.json).
