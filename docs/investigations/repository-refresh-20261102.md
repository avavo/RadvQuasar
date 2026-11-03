# Repository refresh — 2 November 2026

The vendored Mesa base advances from `1c3e49ad4118ad03836b2c8e5c1b6ac949b08dc2`
to [`a1c054214a4a3fdd260e7925429a0221614f7207`](https://gitlab.freedesktop.org/mesa/mesa/-/commit/a1c054214a4a3fdd260e7925429a0221614f7207),
still **27.0.0-devel**. The target was verified against the official Git remote.
The mirror archive SHA-256 is
`92448ae21aa033a55dd00e1b7075a6ac613219e92b67e3e0521aef52c83bce43`.
The import updated 282 files, added 20, removed one and merged ten local files
without conflicts. Restricted upstream directories have no local deviations.
The [current manifest](../../quasar/radv-integration/vendored-mesa-refresh-20261102/source.json)
pins 13,082 source inputs and required absences.

## Final behavior

All variants default BC6H to decoded RGBA16F and BC7 to decoded RGBA8
UNORM/sRGB. ASTC-only 8×8/12×12, legacy dual-copy ASTC8 and BC6H RGB9E5
remain explicit overrides. `QUASAR_BC7_BC3=1` explicitly enables BC7→BC3 in
compressed modes 1/2; changing the BC7 default does not disable BC4/BC5 memory
policies. The cache discriminator includes the new BC7 selector. Cache ABI:
`quasar-bc6-bc7-normal-20261102-v1`.

The `default` build uses automatic Wrapper identity and no additional heap cap.
Named `re9-debug`/`re9-perf` variants retain BC4/BC5 sharing, a 2048 MiB reported
heap and RADV identity. Debug uses O2/memory logging; Perf uses O3/log off.
The heap setting is RE9-specific, not a universal RDR2 memory limit. Normal
BC6H/BC7 storage consumes more memory than the optional lossy carriers.
The [configuration guide](../bcn-configuration.md) documents selectors,
inherited overrides, fallbacks, cache placement and Wrapper boundaries.

The documented `RADV_XCLIPSE_HANG_WA=1` override now reaches the existing
per-draw/per-dispatch drain helper without requiring diagnostic flags.
Draw, compute and ray-tracing call sites are repaired; default mode 2 is
unchanged. This source defect is separate from the new RDR2 memory error.
See the [RDR2 investigation](rdr2-memory-regression-20261102.md).

## Validation

[Reviewed evidence](../../reports/repository-refresh-20261102/README.md) binds
results to the source profile and exact library hashes:

- Fresh Android API 34/AArch64 Debug and Perf builds, 885 targets each, followed
  by a successful incremental rebuild/relink for the drain call-site repair.
  This is not a second clean rebuild of the final source.
- 294,912 actual format-selection comparisons; 12,544 intentional BC7 changes,
  with BC4/BC5 and explicit ASTC/RGB9E5 behavior preserved.
- 72 option/call-site fixtures reproduce and repair the missing legacy drain
  without changing non-Xclipse or default-mode behavior.
- 4,981,600 PM4/NGG/DCC host cases, 1,024 color-policy pairs, 128 upload-reset
  cases and the concurrent option/cache-policy test pass.
- On SM-S926B, normal defaults and all six ASTC8/ASTC12/RGB9E5 opt-in controls
  pass. Fourteen native Debug/Perf image pairs match byte for byte, with intact
  guards. Both ASTC12 Arm-reference fixtures differ by at most 1/255.
- Debug emits memory logs; Perf emits none in the same default probe. GPU fault
  counters remain zero. Initial/final GPU temperatures are 35/42 °C; battery
  temperatures 32.6/33.6 °C. Temperatures are evidence, never stop thresholds.

The [provenance recheck](../../reports/audits/quasar-current-20261102/README.md)
retains the same 12 cross-file spans and 44 short lines, each matched by exact
tokens to a prior manual decision. No additional Jim-derived helper removal or
zero-ancestry claim is made in this refresh. Credits and licenses remain.

No RDR2/RE9 game reproduction, FPS gain, stutter fix, complete CTS result or
new replacement ZIP delivery is established here. Historical packages keep
their original identities and evidence. Mesa chooses its writable Android
cache automatically; `VKD3D_SHADER_CACHE_PATH` stays in the container as requested.
