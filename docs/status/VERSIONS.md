# Versions and legacy work

## Quasar v0.5.8 status

The Xclipse 940 memory policy now enables live Android memory-budget reporting
and the existing large-BO admission guard by default. The guard can reject new
allocations past fixed memory/GTT caps but does not reclaim existing BOs. See
the [release matrix](../releases/0.5.8-validation.md) for build evidence, the
v0.5.7 S24+ baseline, a limited v0.5.8 RE3 menu session with no measured
memory reduction, and pending long-session validation.

## Quasar v0.5.7 status

The Xclipse 940 default BC7 carrier is compact BC3 storage to reduce texture
backing memory. Exact decoded BCn storage remains available as an opt-in. The
source includes a pipeline-cache identity update and selector regression test.
Android and Linux builds, PGO reuse status, and hardware validation are tracked
in the [release matrix](../releases/0.5.7-validation.md).

## Quasar v0.5.6 status

The v0.5.6 source includes GFX10.3 auto-index state reuse and command-recording
measurements. Android ARM64 PGO and no-PGO ThinLTO builds, source-matched PGO
training, and targeted Xclipse 940 Vulkan, mesh/task, and BCn probes passed.
Five-round measurements show mixed PGO results and a remaining CPU gap to the
reference. Linux glibc built in CI, while Linux device validation and other
Xclipse models remain untested. See the
[release notes](../releases/0.5.6.md) and
[validation matrix](../releases/0.5.6-validation.md).

## Quasar v0.5.5

Quasar v0.5.5 adds graphics-stream task and mesh execution, dual BC6H
signedness carriers and Android multi-plane import checks. Android and Linux
glibc ARM64 builds use ThinLTO and a newly trained Xclipse 940 PGO profile.
Targeted 940 Android readback probes passed. Other GPU models, CTS, games and
Linux hardware remain unverified. See the [release notes](../releases/0.5.5.md)
and [validation matrix](../releases/0.5.5-validation.md).

## Quasar v0.5.4

Quasar v0.5.4 extended push-constant invalidation, query synchronization and
bounded compute loop unrolling. Both ARM64 targets retained ThinLTO and reused
the earlier PGO profile. See the [release notes](../releases/0.5.4.md) and
[validation matrix](../releases/0.5.4-validation.md).

## Quasar v0.5.3

Quasar v0.5.3 retained Mesa 27.0.0-devel and the four Xclipse profiles.
Android and Linux glibc ARM64 builds passed with ThinLTO and a reused PGO
profile. Hardware and CTS validation were pending for that revision. See the
[release notes](../releases/0.5.3.md) and
[validation matrix](../releases/0.5.3-validation.md).

## Quasar v0.5.2

Quasar v0.5.2 retained the Mesa 27.0.0-devel
base, added opt-in Xclipse binner/ZPP and per-draw VRS policies, bounded 530 NIR
unrolling, the glibc ARM64 WSI build and ThinLTO. The existing 940 PGO profile
is reused but was not retrained. Android and Linux glibc ARM64 CI builds passed.
Hardware validation remains pending. See the
[release notes](../releases/0.5.2.md) and
[validation matrix](../releases/0.5.2-validation.md).

Quasar v0.5.0 integrates RE4 V4, CPU V7.4 and XPC-08 with Mesa commit
`83f308a58e9c16c5730690944be77f639149bb1d`. See the
[source manifest](../../quasar/radv-integration/vendored-mesa-v050/source.json) and
[integration review](../investigations/quasar-050-integration.md) and
[Xclipse update review](../investigations/quasar-050-xclipse-r3.md).
Device validation is pending. The entries below describe earlier releases.

## Earlier build-recorded profiles


The current build-recorded profile is **v0.4.9T**, derived from S. T contains
the ACO/NIR and Xclipse shader-path changes plus opt-in shader and pipeline
compilation timing. Its Android arm64 release build and ZIP integrity passed;
the package has not been device-validated. It is based on
Mesa 27.0.0-devel commit `327149eb7eb47c6dcf67e9a618ee5597312f4f11`;
the T source identity is pinned in the [T manifest](../../quasar/radv-integration/vendored-mesa-v049t/source.json).
S contains the RDR1 Android WSI fixes and uses the native Quasar driver
directly. Its Android arm64 build and ZIP integrity passed; the final S package
has not yet been installed on a device. The exact v0.4.9M package has separate
device capability evidence for DXVK/VKD3D; see the
[device report](../../data/devices/SM-S926B/2026-12-13-dxvk-vkd3d-compatibility/README.md).
The [2 November](../investigations/repository-refresh-20261102.md) and
[30 October](../investigations/mesa-refresh-20261030.md) refreshes describe
earlier builds. Earlier [RE9 Debug/Perf packages](../../packages/quasar940-adrenotools/re9-debug-perf-20261030/README.md)
retain their Mesa 26.3 base and original hashes.

Release identities are defined by the package metadata, source manifest,
library SHA-256, and matching device evidence. Version numbers alone do not
establish which library was selected in a launcher.

| Version / family | Role | Record |
| --- | --- | --- |
| v0.4.9T | Direct Quasar RADV release build; ACO/NIR/Xclipse revisions and opt-in compile profiling. Android arm64 build and ZIP integrity pass; not device-validated. | [Build validation](../../quasar/radv-integration/vendored-mesa-v049t/build-validation.json), [source manifest](../../quasar/radv-integration/vendored-mesa-v049t/source.json), [package](../../dist/RADV_QUASAR_v0.4.9T.zip) |
| v0.4.9S | Direct Quasar RADV package; RDR1 Android WSI gating, headless-surface advertisement, Xclipse 940 SDMA and user-fence fixes. `QUASAR_RAM` and `QUASAR_ASTC_12` are opt-in. Build and ZIP verified; S itself not device-tested. | [Build validation](../../quasar/radv-integration/vendored-mesa-v049s/build-validation.json), [source manifest](../../quasar/radv-integration/vendored-mesa-v049s/source.json), [RDR1 investigation](../investigations/rdr1-bannerhub-20261213.md) |
| v0.4.9Q | RDR1 Android WSI candidate reached the first-run privacy screen on the SM-S926B after shader precompilation. | [RDR1 investigation](../investigations/rdr1-bannerhub-20261213.md) |
| v0.4.9P | Xclipse 940 SDMA and user-fence workarounds; RDR1 did not reach the first-run screen on this build. | [RDR1 investigation](../investigations/rdr1-bannerhub-20261213.md) |
| v0.4.9N | ADPF duration reporting and thread updates moved to a worker outside the presentation mutex. Android arm64 ThinLTO build; no device latency or game validation. | [Build validation](../../quasar/radv-integration/vendored-mesa-v049n/build-validation.json), [implementation notes](../../quasar/radv-integration/vendored-mesa-v049n/ADPF-ASYNC.md), [source manifest](../../quasar/radv-integration/vendored-mesa-v049n/source.json) |
| v0.4.9M | Built-in BC7 memory profiles and BCn policy updates. DXVK/VKD3D capability gates pass on RADV; no game tests. | [Build validation](../../quasar/radv-integration/vendored-mesa-v049m/build-validation.json), [BCn profile guide](../../quasar/docs/bcn-memory-profiles.md), [device record](../../data/devices/SM-S926B/2026-12-13-dxvk-vkd3d-compatibility/README.md) |
| v0.4.9L | Android loader compatibility fixes for nested mappings and `wsi.present_wait`. Focused FauxVkTest checks pass in both memory modes; RDR2 reset is not resolved by this evidence. | [FauxVkTest and RDR2 comparison](../investigations/faux-comparacao-20261212.md), [source manifest](../../quasar/radv-integration/vendored-mesa-v049l/source.json) |
| v0.4.9K | BO-residency and queue-dependency lifetime fixes for rejected or memory-starved submissions. Focused device probes pass; RDR2 was not tested on this build. | [RDR2 investigation](../investigations/rdr2-reinicio-jim-20261212.md), [source manifest](../../quasar/radv-integration/vendored-mesa-v049k/source.json) |
| v0.4.9e | Software FP64 lowering for weak FMA and fmad, tested with combined operations on Xclipse 940. | [Device report](../investigations/quasar-v049e-fp64.md), [source manifest](../../quasar/radv-integration/vendored-mesa-v049e/source.json) |
| v0.4.9d | Texture filtering fixes tested on Xclipse 940. Combined FP64 shader hangs remain under investigation. | [Device report](../investigations/quasar-v049d-device.md), [source manifest](../../quasar/radv-integration/vendored-mesa-v049d/source.json) |
| v0.4.9c | Xclipse 940 software FP64, shader and query synchronization, and opt-in image features. Android arm64 ThinLTO build. | [Integration report](../investigations/quasar-v049c-xclipse940.md), [source manifest](../../quasar/radv-integration/vendored-mesa-v049c/source.json) |
| v0.4.9b | Xclipse 940 texture descriptors, buffer atomics, command recording and memory improvements. Opt-in FMASK, MinLOD and cooperative matrices. | [Integration report](../investigations/quasar-v049b-jimvulkan.md), [source manifest](../../quasar/radv-integration/vendored-mesa-v049b/source.json) |
| v0.4.9a | Android arm64 release with the v0.4.8 texture defaults and the v0.4.9 RE9 memory profile selected by `QUASAR_RAM=1`. Includes the WoW64 submit branch. | [Configuration](../bcn-configuration.md), [build](../../quasar/BUILDING.md) |
| BC7 memory candidate, 20 October | Conflicting mode-2/BC7-alias/ASTC8 options prefer BC3 alias; other selections and 34 texture shaders preserved. 17 paired-image cases and bounded uploads pass. Game exits remain unresolved; no new HDR/pageable/interlock support. | [Investigation](../investigations/bc7-memory-preference-20261020.md) |
| v0.4.6 MM Memory r2 | Delivered 19 October, following the first 18 October package: BC alias activation, BC5 ASTC 3D and focused carrier round trip. Existing evaluator reports 96 PASS; review found partial-copy/evaluator limits. Game on this exact binary not measured. | [Package](../../packages/quasar940-adrenotools/quasar4-mm-memory-20261018/README.md), [variables](../bcn-configuration.md), [review](../investigations/mm-memory-r2-review-20261019.md) |
| v0.4.5 R4 RE4 Auto | Delivered 18 October: automatic RE4 Mesa cache default, existing unroll/FUSE defaults, parent cache identity preserved; 12 focused native controls, game on this exact binary not tested. | [Package](../../packages/quasar940-adrenotools/quasar4-r4-re4-auto-20261018/README.md) |
| v0.4.5 BCN R3/R4 | BC4–BC7 rounds completed 17 October. R4: BC4/BC5 compressed carriers, optimized BC6H, exact BC7; 118 processes and documented lossy limits. | [R4 closure](../investigations/bcn-r4-20261017.md) |
| v0.4.5 | Delivered 17 October: merged VM/frontface fixes, POPS off, partial compute unroll 8, optional full native ASTC; focused controls, no complete v0.4.4 gate rerun. | [Package](../../packages/quasar940-adrenotools/quasar4-v045-20261017/README.md) |
| v0.4.4 | Delivered 16 October: memory reclamation/policy, BC4/BC5 uploads and expanded BC1 review; ABI v12. Native performance is case-dependent; games/8 GB remain open. | [Package](../../packages/quasar940-adrenotools/quasar4-memory-throughput-20261016/README.md) |
| v0.4.3 | Delivered 16 October: reviewed platform/BCn integration reimplemented, command-buffer lifetime repair and address32 validation; cache ABI v11. Shared bindings and port provenance remain. | [Package](../../packages/quasar940-adrenotools/quasar4-platform-20261016/README.md) |
| v0.4.2 | Delivered 16 October: local BCn controller/encoders, RGB/PVRTC fixes, expanded regression; cache ABI v10. | [Package](../../packages/quasar940-adrenotools/quasar4-independent-bcn-20261016/README.md) |
| v0.4.1 | Previous release: Quasar exact BC4–BC7 kernels/controller, vendored Mesa base `3c51dc0c`, cache ABI v9. | [Package](../../packages/quasar940-adrenotools/quasar4-own-bcn-20261015/README.md) |
| v0.4.0 | Initial release from the vendored, updated Mesa source tree. | [Packages index](../../packages/quasar940-adrenotools/README.md) |
| v0.3.2–v0.3.4 series | Presentation, integration, and performance iterations dated 15 October. | [Investigations](../investigations/README.md) |
| v0.3.5–v0.3.7 | Performance, compute, and NIR bounds iterations preceding the Mesa source integration. | [Package history](../../packages/quasar940-adrenotools/README.md) |
| v0.3.1 | Residual provenance review; actual phone Download library used as the comparison baseline. | [Package](../../packages/quasar940-adrenotools/quasar4-owned-residual-20261014/README.md) |
| v0.3.0 | Earlier replacement/audit checkpoint; later provenance review supersedes broad removal claims. | [Package](../../packages/quasar940-adrenotools/quasar4-owned-20261014/README.md) |
| v0.2.8–v0.2.9 | Minimal and diagnostic implementation checkpoints. | [Package history](../../packages/quasar940-adrenotools/README.md) |
| v0.2.7 | Parity profile dated 14 October. | [Package](../../packages/quasar940-adrenotools/quasar4-parity-20261014/README.md) |
| Earlier MAGELLAN / bring-up profiles | Historical reproduction and investigation inputs. | [Archive](../../archive/documentation/README.md) |

## Reproducing older versions

The active build uses `mesa/` and the current source profile. Historical patch
series under `quasar/radv-integration/` are retained for bisecting and rebuilding
old revisions, not applied on top of the current source tree. Restore the
matching repository revision and external inputs before using an older manifest.
An old manifest cannot restore the source by itself.

Dated reports preserve negative results and previous assumptions. Consult the
current status before interpreting them as present-day support. Raw device
captures and build binaries remain local; reviewed public derivatives retain
hashes and publication metadata. Required third-party notices and provenance
records remain part of the history.
