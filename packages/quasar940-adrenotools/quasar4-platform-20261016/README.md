# Quasar v0.4.3 — platform integration

This successor to v0.4.2 reimplements the reviewed Xclipse integration routines
in local Quasar modules: BCn views/storage sharing and upload transactions,
device/memory policy, queue context and power setup, draw overrides, descriptor
LOD packing, Android layouts and fence preparation. It also fixes duplicate
command-buffer tracking allocation and rejects invalid address32 ranges.

Mesa 26.3.0-devel base: `3c51dc0c602d6370e18ac1bfe7e6f6c68416fbbf`.
Cache ABI: `quasar-mesa-port-contract-abi-v11`.
Library SHA-256:
`b8bc4f9a406f7841ee5ba720371ad563c85babc71eb9af9ed4c7ae962a1ca9f9`.

Validation passes 1,116 seeded executions, 151 standard native controls and
40 material pairs. The broader 145-case suite preserves its explicit
PASS/EXECUTED/QUERY_ONLY/SKIP classifications; 52 executed raster readbacks match
v0.4.2. Requested alias flags produce equal images in 25 pairs; actual surface
sharing is not independently instrumented. GPU fault counters stay unchanged.

The package verifier produced the driver ZIP and separate local source/evidence
archive. `Quasar-v0.4.3-platform.zip` is in the phone's Download directory with
SHA-256 verified:
`9b182ec0e47c12932c720047769e83e9058a65c9d9a7d95156e2add43fe6d929`.
The launcher's driver selection was preserved. See the
[delivery receipt](../../../data/devices/SM-S926B/2026-10-16-port-contract/public/delivery.json).

The package is intended for a compatible custom-driver loader on the validated
SM-S926B / Xclipse 940. It does not replace the Android system driver. Import
`Quasar-v0.4.3-platform.zip` through the loader's driver-import interface.
Keep the previous package available for comparison or rollback.

Exact BCn decoded storage remains the default. Experimental BC3/EAC storage
remains lossy and disabled. The general shader backend remains Mesa ACO;
the restricted Quasar backend is optional. Historical porting provenance and
required notices remain; this is not a clean-room or exclusive-authorship claim.

[Device evidence](../../../data/devices/SM-S926B/2026-10-16-port-contract/README.md)
· [Implementation and limits](../../../docs/investigations/port-contract-regression-20261016.md)
· [Source profile](../../../quasar/radv-integration/vendored-mesa-port-contract-20261016/README.md)
· [Current status](../../../docs/status/STATUS.md)
