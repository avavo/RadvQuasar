# BC1 and the unresolved RE2 material defects

BC1 is relevant to the reported clothing, hair and foliage defects. The
[previous extraction](re2-real-bcn-samples-20261010.md) identified BC1 UNORM
ATOS resources associated with those materials. Their RGB channels hold
material data; alpha 255 does not establish that the shader receives the
correct cutout/translucency information. The actual resource descriptors and
shader used by a defective draw have not been captured.

The [earlier game captures](re2-r8-materials-20261011.md) show foliage surfaces
without the expected cutout and clothing defects that change with view angle
and wetness. They also document persistence of the clothing defect with BC7
ASTC conversion disabled. These observations keep material sampling, resource
bindings, shader lowering and synchronization open. They do not identify a
single fault or establish that all symptoms share a cause.

## Code paths reviewed

`quasar_bc_decoded_format()` accepts BC4–BC7 only. BC1 is excluded from the
emulated upload transaction and decoded-plane selection. Its UNORM/sRGB and
RGB/RGBA interpretation follow the native Mesa/AMD format and image-view
paths. The BC4-to-BC3 channel remapping does not apply to BC1. The logical
RGB8 backing-format override also does not select BC1.

Pending writes from an earlier emulated BCn upload are resolved by
`quasar_meta_resolve_bc_upload()` at cache-flush emission. This is relevant
when a command buffer mixes native BC1 and emulated formats; the format's
native decoder alone cannot establish correct state or visibility in the
game. No speculative BC1 decoder, alpha override or global device-idle patch
is introduced by this review.

## Current validation protocol

The v0.4.4 library is compared directly with Samsung on the SM-S926B. The
focused matrix covers four BC1 interpretations: RGB/RGBA, UNORM/sRGB, with
25 core operations and additional legacy/KHR uploads. It includes filtering,
mipmaps, mutable views, gather, alpha operations and copies. Requested
filter-minmax is not included because the Samsung control does not expose it.

The [private-asset runner](../../quasar/scripts/review-bc1-assets.py) additionally
checks all 14 previously extracted BC1 mip payloads: clothing, hair and two
plant resources. It validates original block hashes and dimensions, stages
them in a separate laboratory directory and compares complete RGB/A readbacks
byte for byte against Samsung, both directly and through the installed
Wrapper with its separate BCn emulation disabled. Payloads and images remain local. This nearest
sampling control does not execute the game's material shader or reproduce its
streaming and resource-binding behavior.

Both runners check GPU counters and concurrent workloads, preserve app and
launcher configuration, and pause at battery temperature 42 C. The earlier
historical native comparisons are context, not certification of this binary.

The focused matrix uses a separately built reference-capture probe. Its build
script changes only the stock capture's unsupported CPU filtering check and
oracle label; the common probe source is preserved. The candidate still
requires the complete Samsung readback and tolerance zero. The initial matrix
attempt stopped at the unsupported CPU trilinear reference and was retained
locally. That incomplete attempt is excluded from the final comparison count.

For stock capture mode, a reported CPU `FAIL` or mismatch count is not the
reference verdict: that calculation is not a valid filtered-image oracle.
Public records retain the reported status explicitly as capture-only. Every
Quasar comparison still requires `oracle=stock`, zero differences and intact
readback guards.
Final hash-bound results are recorded with the
[release evidence](../../data/devices/SM-S926B/2026-10-16-memory-throughput/README.md).

## Real-asset result

All 14 BC1 mip payloads match Samsung byte for byte on both paths: 28
comparisons from 42 executions, with complete RGB/A readbacks and unchanged
GPU counters. The library SHA-256 is
`e687d97cc03607523d3764da84ff54c2ed9117c851a608f774d3ff285c85fbe8`.
This confirms the isolated sampling of the extracted data, not the game's
material inputs or the absence of every possible BC1-related defect.

The first attempt stopped because the new verifier did not yet accept the
Wrapper's explicit `Wrapper(Quasar ...)` device name. Its completed native
readback and logs were preserved locally. The corrected verifier requires
that identity explicitly and rejects a Samsung identity on the Quasar path.
The complete fresh run above provides the release evidence.

## Upload and draw within one command buffer

The new [streaming control](../../quasar/tools/vk-bc1-stream-probe.c) binds the
graphics pipeline, texture descriptor, push constants and viewport before
recording its uploads. Eight alternating BC1 color payloads are uploaded and
sampled in the same command buffer, with transfer/fragment dependencies and
no CPU wait between updates. Optional BC4, BC7 or both are uploaded between
the BC1 copy and draw, exercising the driver's emulation and state restoration.
Separate render targets and guarded readbacks check every update after the
final finite fence wait.

All four BC1 interpretations and four interleave modes pass on v0.4.3 and
v0.4.4: 32 cases, 256 draws, zero incorrect components and unchanged GPU
counters. This is a single-queue synthetic streaming control. It does not
cover the game's multi-queue synchronization, descriptor indexing, resource
aliasing or material shader. An initial attempt stopped before drawing because
the new runner pointed at the shader directory of another probe; that setup
failure was preserved and the final shader identities were verified.

## Sampling matrix result

All 116 pairs match Samsung exactly: 100 core-operation pairs and 16 additional
legacy/KHR upload pairs. No cases are skipped in this focused matrix. The
[public review](../../data/devices/SM-S926B/2026-10-16-memory-throughput/public/bc1-review.json)
retains raw hashes and distinguishes capture-only CPU reports from the exact
Quasar/Samsung verdict. These results support the operations tested, while the
reported game rendering defect remains unresolved.
