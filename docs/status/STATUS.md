# Current status

The [rc14 MultiPGO Android package](../releases/0.5.8-multi-pgo.md) combines
profiles trained on the Xclipse 540 and 940 for the same source revision.
Targeted synthetic checks do not establish game stability or validation on
other Xclipse models.

## Quasar v0.5.8 status

Xclipse 940 enables live Android memory-headroom reporting through
`VK_EXT_memory_budget` and the existing large-BO admission guard by default,
with `QUASAR_MEMORY_LIMITS=0` as an opt-out. The guard can reject new
allocations beyond fixed memory/GTT caps. Neither behavior reclaims existing
BOs or guarantees a specific process footprint. A short v0.5.8 RE3 session
reached the in-game menu with a stable, high footprint similar to the v0.5.7
baseline. Reduced memory use and long-session stability remain unproven. See the
[release notes](../releases/0.5.8.md) and
[validation matrix](../releases/0.5.8-validation.md).

## Quasar v0.5.7 status

The Xclipse 940 BC7 default uses the compact BC3 carrier to reduce texture
backing memory. Exact decoded storage remains an opt-in. The v0.5.7 source
reuses the v0.5.6 PGO profile and does not claim new hardware validation.
Android ARM64 and Linux glibc ARM64 CI builds passed in runs `52205322617`
and `52205322688`. See the
[release notes](../releases/0.5.7.md) and
[validation matrix](../releases/0.5.7-validation.md).

## Quasar v0.5.6 status

The source contains GFX10.3 auto-index state reuse and a single-evaluation
Xclipse 940 post-draw policy check. Android ARM64 PGO and no-PGO ThinLTO
packages built in CI and passed exact-package Vulkan, mesh/task, BCn and scene
execution probes on the SM-S926B. The five-round CPU comparison shows a
workload tradeoff and a remaining gap to the reference driver. The Linux glibc
package built and passed package checks in CI. Linux hardware rendering remains
untested. The last full host suite had 197 missing-evidence
errors and seven historical assertion failures. See the
[release notes](../releases/0.5.6.md) and
[validation matrix](../releases/0.5.6-validation.md).

## Quasar v0.5.5

The current source includes Xclipse graphics-stream task/mesh emulation,
BC6H dual signedness carriers, Android multi-plane import checks and
source-derived 550, 950 and 960 profiles. Xclipse 940 readback probes cover
selected mesh, task and BCn paths. Hardware coverage for other models,
Vulkan CTS and game testing remain separate requirements. See the
[release notes](../releases/0.5.5.md) and [validation matrix](../releases/0.5.5-validation.md).

## Quasar v0.5.4

Push-constant invalidation and Xclipse query synchronization were extended.
The 540 and 920 compute paths use bounded loop unrolling. The unpopulated
BC6H shadow image was removed. Full task/mesh emulation and several additional
compatibility changes remain open. Hardware, CTS and game validation remain
pending. See the [release notes](../releases/0.5.4.md) and
[validation matrix](../releases/0.5.4-validation.md).

## Quasar v0.5.3

The source extends Xclipse filtering, dynamic-state tracking, float atomics,
bounded instanced ZPP and mutable BC6H view handling. MSAA color compression
policies are conservative across the four target models. Both release targets
retain ThinLTO and reuse an earlier 940 PGO profile. No new hardware training
was performed. See the [release notes](../releases/0.5.3.md) and
[validation matrix](../releases/0.5.3-validation.md) for unimplemented work
and pending device, CTS and game tests.

## Quasar v0.5.2 — 27 December 2026

The source adds Linux glibc X11/Wayland WSI, ThinLTO release builds, opt-in
per-model Xclipse binning/ZPP and safe per-draw VRS, bounded Xclipse 530 NIR
unrolling, and fewer repeated GFX10.3 index-type writes. Xclipse 940 task
shader exposure is opt-in. Android ARM64 and Linux glibc ARM64 CI builds passed
with ThinLTO and the reused PGO profile. PGO was not retrained for this source.
Hardware, CTS, DXVK/VKD3D-Proton gameplay and performance validation remain pending. See the
[release notes](../releases/0.5.2.md) and [validation matrix](../releases/0.5.2-validation.md).

## Quasar v0.5.1 — 27 December 2026

The release updates Xclipse 530 and 920 Android image import, context
restoration, buffer reuse and memory-budget reporting. Additional Vulkan
extensions are exposed through shared Xclipse paths. Android ARM64 ThinLTO
reuses the earlier 940 PGO profile. The separate Linux glibc ICD uses the
[glibc configuration](../glibc.md).

Host checks and cross-compilation do not establish game stability. The 920
black-screen and crash report has no recorded exception stack. Device testing
and Vulkan CTS remain pending. See the [530/920 review](../../quasar/docs/xclipse-920-530-review.md).


## Quasar v0.5.0 — 26 December 2026

The 0.5.0 source integrates RE4 V4, CPU V7.4, XPC-08 and the
Xclipse R3/R12 review on Mesa `83f308a58e9c16c5730690944be77f639149bb1d`. Android ARM64 compilation and host
checks passed. The [build record](../../quasar/radv-integration/vendored-mesa-v050/build-validation.json)
pins the release hashes. No on-device validation has been recorded for this
build. Bio4, BOTWRecomp, Xclipse 530 texture issues and Xclipse 540 behavior require device retesting. The [Linux glibc build](../glibc.md) has separate validation limits.

## Quasar v0.4.9AP — 15 December 2026

The current experimental source profile adds a BC7-to-ASTC 4x4 path for
Xclipse 530 while carrying the earlier Xclipse 920 work. Android ARM64 and ZIP
checks and the recorded host BCn and memory-layout checks passed. The A55 run
rendered at about 21.6 FPS but later stalled, and visual artifacts remain
reported. The Xclipse 920 awaits hardware validation. See the
[AP test note](../../quasar/docs/a55-v049ap-bc7-astc.md).

## Quasar v0.4.9AI — 15 December 2026

The experimental Xclipse 920 profile adds synchronization, color export,
single-sample CMASK, indexed multiview, low-VA and Android linear-buffer changes.
The ARM64 build, ZIP checks and five host suites passed. S22 hardware validation
remains pending. The [920 review](../../quasar/docs/xclipse-920-v049ai-review.md)
records the changes and the remaining FMASK work.

## Quasar v0.4.9AH — 15 December 2026

The active source profile includes the Xclipse 530 coherent-load policy and a
linear swapchain allocation request for the Exynos 1480. The A55 Control report
confirmed low buffer addresses and reported six gralloc failures with a black
screen. The ARM64 build and host layout checks passed. Device video validation
remains pending. See the [WSI review](../../quasar/docs/xclipse-530-v049ah-linear-wsi.md).

## Earlier checkpoints

Updated 2026-12-13. The current build-recorded profile is **Quasar v0.4.9T**,
based on Mesa **27.0.0-devel** at
[`327149eb7eb`](https://gitlab.freedesktop.org/mesa/mesa/-/commit/327149eb7eb47c6dcf67e9a618ee5597312f4f11).
The [T manifest](../../quasar/radv-integration/vendored-mesa-v049t/source.json)
records its source inputs and shader/compiler changes. The Android arm64 release
build and ZIP integrity passed; T has not been device-validated. See the
[T build record](../../quasar/radv-integration/vendored-mesa-v049t/build-validation.json).
Quasar RADV is the package default. `QUASAR_RAM=1` is off by default;
`QUASAR_ASTC_12=1` explicitly opts BC7 into ASTC 12×12. See the
[BCn configuration](../bcn-configuration.md).

The v0.4.9M library passed the recorded DXVK 3.2.1 and VKD3D-Proton 3.2
capability gates with Quasar RADV. This is a capability probe, not a game, CTS
or full runtime test.
[Device record](../../data/devices/SM-S926B/2026-12-13-dxvk-vkd3d-compatibility/README.md).

## RDR2 regression review

The v0.4.9i record shows an S2MPU-blocked GPU write, graphics timeout, failed
recovery and watchdog reset. The v0.4.9h capture shows the blocked write and
timeout but ends during recovery. The source fix in v0.4.9k retains resident
BOs and queue dependencies until the kernel accepts submission; its focused
probes passed, but RDR2 was not tested on that build. v0.4.9l passed the recorded
FauxVkTest checks in both memory modes. Those checks do not prove game stability.

The user also reported purple textures with the RAM profile. A lossy BC7→ASTC
12×12 default was removed; `QUASAR_ASTC_12=1` now opts into that carrier.
This is a plausible match for the color issue, not a confirmed in-game fix:
there is no RDR2 run on M, N or S. The current record
shows **no proven new RDR2 regression after v0.4.9k and no confirmed RDR2 fix**.
See the [detailed comparison](../investigations/rdr2-reinicio-jim-20261212.md)
and [FauxVkTest record](../investigations/faux-comparacao-20261212.md).

## November 2026 checkpoints

The documented `RADV_XCLIPSE_HANG_WA=1` override is restored at draw,
dispatch and ray-tracing call sites, independently of diagnostic flags.
This is separate from the new RDR2 `ERR_GFX_D3D_DEFERRED_MEM` report.
The laboratory SM-S926B's v0.4.9 library reports a 2 GiB heap; an override
reports 8 GiB. The user clarified that RDR2 fails on a different device;
that device and driver remain unidentified, so this query is not its diagnosis.
The [RDR2 investigation](../investigations/rdr2-memory-regression-20261102.md)
records the evidence and the missing game reproduction; no root cause or fix
is claimed solely from the error name.

Earlier [RE9 packages](../../packages/quasar940-adrenotools/re9-debug-perf-20261030/README.md)
retain their Mesa 26.3 base and original hashes. Their paired images match,
but timing did not show consistent GPU improvement or a game FPS gain.
RE9 stability, RDR2 regression resolution and stutters remain open.
The Mesa cache is automatic; the vkd3d cache path remains in the container.

## Historical checkpoints (20 October and earlier)

Updated 2026-10-20. The [BC7-default candidate](../investigations/bc7-default-20261020.md)
uses BC3/eligible shared storage by default. ASTC8 overrides BC3 and disables
alias automatically. The cold BCn compilation mutex fix is included. The final
library passes 432 guarded sampled textures, 46,080 samples, marker writes and
3,585 HDR prototype compute cases. No game logs were collected. Game exits and
8 GB sessions remain unresolved. Interlock/pageable are not newly enabled;
the exact requested progress-marker name is unregistered. The
[HDR r3 encoder](../investigations/bc6h-astc-hdr-r3-20261020.md) is 27.6%
faster in the paired CPU workload with identical bytes; native HDR texture
sampling remains unvalidated. The [current audit](../reports/audits/quasar-current-20261020/README.md)
retains ten lexical windows and 42 short lines, without a zero-Jim claim.

Previous experimental PC delivery:
[ASTC optimized candidate](../../packages/quasar940-adrenotools/quasar4-astc-opt-20261019/README.md),
source `f4d078100`, host/build tested only; no ADB or device tests, as requested.
ZIP/TXT hashes are verified in PC Downloads. The preceding experimental delivery:
[BC7 ASTC8 option](../../packages/quasar940-adrenotools/quasar4-bc7-astc8-20261019/README.md),
default off, with ZIP/TXT verified in PC and phone Download.
Latest regular package:
[Quasar v0.4.6 MM Memory r2](../../packages/quasar940-adrenotools/quasar4-mm-memory-20261018/README.md),
built on R4 RE4 Auto. Its ZIP and library hashes match the recorded package;
its historical source profile pins 13,017 inputs and requires the matching
revision to reproduce. The delivery record places r2 in PC
and phone Download; selection and game FPS/memory on this exact library have
not been confirmed.

## Working-source candidates

The standalone [BC6H ASTC HDR encoder](../investigations/bc6h-astc-hdr-prototype-20261019.md)
passes 34,304 Arm-decoded host blocks and 3,585 GPU compute cases. Its 31,744
constant cases preserve FP16 exactly. Native HDR sampling remains unvalidated;
stock and Quasar expose no sampled support for the queried HDR formats. Lossy
quality also remains open. This prototype does not add a runtime variable,
production carrier pipeline, new driver library or ZIP.

The [ASTC encoder optimization](../investigations/astc-optimization-20261019.md)
pins 13,041 inputs. It reduces repeated BC5 palette/weight work and reuses BC7
endpoint/projection calculations. All 1,310,720 BC5 and 65,792 BC7 host blocks
match prior output; Arm decoding and SPIR-V validation pass. Measured CPU time
falls 36–69% for BC5 and 3–9% for most BC7 cases; two adversarial BC7 cohorts
are effectively tied. No ADB was used as requested, and GPU/game performance
is unmeasured. Previous deliveries retain their original identities.
The fresh 877-step Android build passes; its other 30 Quasar shaders match r9.

The latest [contract review r9](../investigations/port-contract-r9-20261019.md)
rewrites PM4 preamble routing, shares eleven geometry decisions, consolidates
the DCC-MSAA gate and removes two unused macros. All 4,981,600 main host pairs
and 33,600 r8 controls agree. Its profile pins 13,038 inputs. The lexical scans
retain ten windows and 42 short lines with manual decisions. No zero-ancestry
claim is made. ADB was empty in that round; device validation is pending.

The previous [residual review r8](../investigations/port-policy-residuals-r8-20261019.md)
rewrites the compute local-ID and NGG streamout integrations. All 33,600 actual
assignment comparisons agree. The new source profile pins 13,037 inputs.
The broader cross-file scan retains 12 reviewed lexical matches; zero in the
older comparator is not a zero-Jim certificate. ADB had no devices, so runtime
validation of this new library remains pending. Previously delivered ZIPs and
their device results keep their original hashes.

The next source profile adds [optional BC7→ASTC 8×8](../investigations/bc7-astc8-option-20261019.md)
using `QUASAR_BC7_ASTC_8X8=1`, default off. Original blocks are retained, with
whole-block partial updates, matching UNORM/sRGB views and a separate opt-in
cache UUID. Image requirements for 4096² drop from 80 to 20 MiB, or 106.75 to
26.75 MiB with 13 mips. This fast encoder is lossy; game/FPS validation remains
open. The delivered MM Memory r2 package is separate. The r7 evidence below
remains tied to its original library hash.

The [seventh 19 October round](../investigations/port-policy-schema-r7-20261019.md)
follows [runtime r6](../investigations/port-policy-runtime-r6-20261019.md).
It extracts explicit descriptor/hardware/meta-key contracts, names the GS
copy-input metadata, groups three SPIR-V stage rules and four register layouts,
and generates export maps from existing canonical symbol lists.
Textual context matches move 190 â†’ 180 â†’ 155 â†’ 102 â†’ 52 â†’ 28 â†’ 9 â†’ 0.
Schema, namespace and metadata changes are separated from dispatcher work.
Zero overlap in this comparator is not exclusive-authorship or clean-room
certification. The three standard ICD names remain in the library and lists;
compiler/hardware/meta keys and the NIR flag preserve their bytes.

Host actual-type/body comparisons pass for 65,536 compiler-key, hardware-key
and NIR-layout pairs each, 256 meta keys, 1,048,576 stage/decoration cases and
1,048,576 register traces. The schema also passes on Android. The real NIR
module passes 4,242 debug-validator cases; the real SPIR-V parser accepts two
valid GS/fragment shaders and rejects three invalid stage/decorations. A
negative-fixture ID correction is disclosed. Valid Mesh PerView has extracted
callback coverage, without a complete Mesh SPIR-V case.

The fresh 875-step build and 13,034-input source identity pass. Four exports,
cache UUID, 317 capability rows and 153 feature values match r6. Twenty-one
native controls pass. Twenty-eight BCn pairs preserve exact pixels/status in
56 processes: 32 CPU PASS and 24 FAIL equally in both libraries. Two Android
release controls pass for 32 frames, zero/one wait semaphore, real gralloc,
native fences and zero incorrect pixels; no concurrent compositor or ADPF
service delivery test. All six GPU counters stay zero. GPU 50–56 C,
battery 42.2–43.9 C, without temperature/battery pauses.
Game/FPS, RAM pressure and full CTS remain open. This source candidate remains
separate from the delivered MM Memory r2 ZIP; Winlator selection is unchanged.

[Expanded validation of this same binary](../reports/audits/quasar-port-policy-r7-expanded-20261019/README.md)
records 88 identical r6/r7 BCn pairs and 204 processes with device states:
12 descriptor/reset, six synchronization and eight cache controls pass; two
default-policy async-upload controls are SKIP. Split-family controls use a
per-process opt-in. Four warm cache loads confirm eight application pipeline
hits with compilation prohibited, including r6â†”r7. CPU quality remains separate:
59 PASS/29 FAIL per driver. RGBA16F HDR is exact in the float control; RGB9E5
loses precision. BC7 partial-copy output remains unchanged when aliasing is
disabled. GPU counters stay zero. No production source or app settings change.

## MM Memory r2 and configuration

BC storage aliasing now activates after two initialization/layout fixes.
BC5 UNORM stays ASTC in compressed mode 2 and now defaults to ASTC for 3D
images as well. BC4 UNORM still defaults to BC3, BC6H to RGBA16F and BC7 to
RGBA8. See [defaults and variables](../bcn-configuration.md).

RGB9E5 is enabled by `QUASAR_BC6H_RGB9E5=1`. BC7â†’BC3 with shared storage
requires both `QUASAR_BCN_COMPRESSED=2` and `RADV_XCLIPSE_BC7_ALIAS=1`;
the alias has no effect on BC7 RGBA8 in mode 1. BC5 UNORM remains ASTC.
Mode 2 also selects signed EAC unless `RADV_XCLIPSE_BCSNORM_EXACT=1`;
`RADV_XCLIPSE_BC7SRGB_RGBA8=1` separately preserves BC7 sRGB as RGBA8.

The r2 copy workaround covers a focused same-recording carrier round trip.
The [19 October review](../investigations/mm-memory-r2-review-20261019.md)
found an image-wide marker with no partial-region/mip scope and false-PASS
paths in the evaluator. The 96 actual logs all contain results, with 50 exit 0
and 46 exit 1 including expected lossy comparisons; GPU counters had no delta.
RGB9E5/EAC quality bounds and game validation remain open. The alias is opt-in
and experimental. The historical 96-PASS report is not a complete release gate.

The [Miles Morales investigation](../investigations/spiderman-mm-memory-20261018.md)
records Android lmkd exits and earlier memory-option runs. Their memory
reduction is not a measurement of this exact r2 binary. Build with the
[matching historical source revision](../../quasar/BUILDING.md); current helpers
select the 30 October refresh manifest.

The [October 17–18 checkpoint](../investigations/quasar-045-re4-checkpoint-20261018.md)
records the completed BC4–BC7 work, Wrapper/Wine investigations, RE4 startup,
memory and input latency, final configuration, and package identities.

## Completed BC4–BC7 R4 baseline

[BCN R4](../investigations/bcn-r4-20261017.md) completed 118 processes
with stable GPU fault counters. BC4 UNORM defaults to the BC3 carrier and
BC5 UNORM 2D to ASTC fast8. These are lossy: maximum measured errors were
two and 18 levels respectively. Exact R8/RG8 alternatives remain available.
In that R4 baseline, BC4 SNORM and BC5 SNORM/3D retain exact decoded storage.
The current 0.4.6 defaults for BC5 3D are described above. BC6H defaults to
RGBA16F with optimized SPIR-V; RGB9E5 is optional for unsigned BC6H. BC7
remains RGBA8. BC6H split storage and the slower BC7 ASTC candidates were
not integrated. These choices close the requested rounds; synthetic results
do not certify game appearance or a general FPS improvement.

## RE4 automatic configuration inherited from 0.4.5

The inherited profile recognizes the exact executable basename `re4.exe` and sets
the Mesa disk cache limit to 2 GiB before Vulkan instance initialization.
Explicit and legacy cache limits take precedence. Other executables retain
the previous limit. Partial unroll 8 and the RE Engine FUSE fix were already
defaults. Shader compiler and pipeline-cache identity are unchanged from R4.
Ten profile cases and two native graphics controls passed on the preceding
R4 RE4 Auto library, with no GPU fault-counter delta and its parent cache UUID
preserved. Those controls were not rerun on MM Memory r2.

Use the [FEX preset and reduced configuration](../investigations/re4-auto-profile-20261018.txt).
Of the submitted 16 entries, 15 can leave the manual environment field with
the new driver and selected preset. `VKD3D_SHADER_CACHE_PATH` stays in the
launcher to preserve the existing cache. The 2 GiB limit is disk space,
not reserved RAM. The final preset's import/selection was not confirmed.

## Game evidence and remaining limits

RE4 reached actual gameplay with the preceding REEngine driver and corrected
Wrapper/launcher settings. The user resolved the latest opening failure by
removing the Shader Model override inherited from the container. FUSE scans
were mitigated by the empty `natives/STM/.ciopfs` marker and a local mirror.
Read [startup and performance](../investigations/re4-startup-performance-20261018.md)
for scene and clock differences. Reported 20–38 FPS observations are not a
controlled code A/B. A LOW_MEMORY exit was confirmed; another exit was
EXIT_SELF. Sustained memory use, repeated startup and input latency remain
open. The Wine self-context patch is experimental and excluded from driver ZIPs.
The later Zelda report prevents marking its water, foliage and text defects fixed.

Temperatures are recorded without automatic battery/temperature pauses,
per the user's 17 October preference. Android/kernel thermal controls are
unchanged. Workload, identity, timeout and GPU fault checks remain in force.
Reviewed summaries and synthetic logs are in
[public evidence](../reports/validation-20261018/README.md); raw captures stay local.

## Historical v0.4.4 baseline (16 October)

The following record belongs to the earlier v0.4.4 binary and is not a full
regression run of the new R4 RE4 Auto package.

Updated 2026-10-16. [Quasar v0.4.4](../../packages/quasar940-adrenotools/quasar4-memory-throughput-20261016/README.md)
is packaged and delivered to the phone's Download directory with its ZIP hash
verified. The launcher's driver selection was preserved.

The driver uses vendored Mesa 26.3.0-devel base `3c51dc0c`, cache ABI v12.
BC4/BC5 exact uploads distribute each block across four invocations. Allocation
protection scales to physical memory, budgets share a 250 ms memory snapshot,
and command-buffer reset can release retained upload storage. A release-reset
control returns 2 MiB that v0.4.3 retained; this is not a measured game RSS saving.
The BO pool supports bounded trimming and a single retry after reclaiming
cached entries; active command-BO cache population was not observed.

BC6H/BC7 and the fragment subgroup policy retain the v0.4.3 implementations
after unsuccessful performance experiments were rejected. BC1–BC3 remain
native. Exact decoded BC4–BC7 storage remains the default; optional compressed
encoders are lossy and disabled. Shared bindings, third-party notices and
historical port provenance remain applicable.

## Validation

- 558 candidate seeded BCn fixtures paired with v0.4.3: 1,116 executions pass
  unchanged CPU thresholds and readback guards.
- 151 standard native controls pass: 120 BCn, 18 Wrapper copies, 13 general.
- 145 broader cases: 82 PASS, 53 EXECUTED, five QUERY_ONLY and five SKIP.
  All 52 executed raster scene readbacks match v0.4.3.
- 40 independent CPU-reference material pairs pass. RGB/host-copy and four
  PVRTC fixture groups pass. Requested alias flags match in 25 render pairs;
  actual alias activation is not independently instrumented.
- Focused BC1 testing: 116 exact Samsung pairs, 14 real RE2 BC1 mip payloads
  identical directly and through the Wrapper, and 32 same-command-buffer
  streaming cases / 256 draws across v0.4.3 and v0.4.4.
- Fresh host decoder/platform checks pass. Unchanged encoder and Android
  queue-policy evidence is retained with its source identities. The tested
  library is the output of a fresh serial build; no second rebuild is claimed.
- GPU counters remain unchanged. Thermal pauses use battery temperature 42 C.

[Evidence](../../data/devices/SM-S926B/2026-10-16-memory-throughput/README.md)
· [Memory and performance report](../investigations/memory-throughput-20261016.md)
· [BC1/material review](../investigations/bc1-material-review-20261016.md)

## Performance and open limits

The fresh five-trial cohort measures 18.2%/37.4% less BC4/BC5 GPU upload time
than v0.4.3. Results vary across cases. Two small OIT cases have higher medians;
a duplicate-binary control also shows substantial timing variation. These
negative observations remain published. Stable-clock parity and game FPS
improvements are not established.

The connected SM-S926B has 12 GB RAM. RE2 DX12 opening/crashing on 8 GB phones
has not been reproduced or certified fixed. The provided reports do not
establish a CMA cause, Wrapper staging leak or kill reason. Exact BCn textures
still retain their original and decoded planes, which can consume substantial
RAM. Full CTS, physical display scanout and RT execution remain unvalidated.

The sampled ATOS resources from clothing, hair and plants are BC1 UNORM with
material data in RGB. Their isolated readbacks pass, including the installed
Wrapper path. The actual defective game draw, resource bindings, material
shader and streaming behavior remain open. Texture/material defects are not
classified as fixed.

Earlier CPU probes passed x64/FEX and x86 WOW64 through FEX and Box64. The
isolated Wine laboratory did not obtain DX11/DX12 passes and was stopped.
Proton ARM64/x86-64 and real DXVK/vkd3d-proton game-path validation remain open.
See the [runtime report](../investigations/own-bcn-runtime-20261015.md).

[Roadmap](../../ROADMAP.md) · [Versions and legacy](VERSIONS.md)
