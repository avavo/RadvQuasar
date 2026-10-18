# Current status

Updated 2026-10-18. Latest delivered package:
[Quasar v0.4.5 R4 RE4 Auto](../packages/quasar940-adrenotools/quasar4-r4-re4-auto-20261018/README.md).
The ZIP was copied to PC and phone Download and its hash verified. Selection
of this new package in the launcher and RE4 gameplay on this exact binary
have not been confirmed.

The [October 17–18 checkpoint](../docs/investigations/quasar-045-re4-checkpoint-20261018.md)
records the completed BC4–BC7 work, Wrapper/Wine investigations, RE4 startup,
memory and input latency, final configuration, and package identities.

## Completed BC4–BC7 work

[BCN R4](../docs/investigations/bcn-r4-20261017.md) completed 118 processes
with stable GPU fault counters. BC4 UNORM defaults to the BC3 carrier and
BC5 UNORM 2D to ASTC fast8. These are lossy: maximum measured errors were
two and 18 levels respectively. Exact R8/RG8 alternatives remain available.
BC4 SNORM and BC5 SNORM/3D retain exact decoded storage. BC6H defaults to
RGBA16F with optimized SPIR-V; RGB9E5 is optional for unsigned BC6H. BC7
remains RGBA8. BC6H split storage and the slower BC7 ASTC candidates were
not integrated. These choices close the requested rounds; synthetic results
do not certify game appearance or a general FPS improvement.

## RE4 automatic configuration

The new driver recognizes the exact executable basename `re4.exe` and sets
the Mesa disk cache limit to 2 GiB before Vulkan instance initialization.
Explicit and legacy cache limits take precedence. Other executables retain
the previous limit. Partial unroll 8 and the RE Engine FUSE fix were already
defaults. Shader compiler and pipeline-cache identity are unchanged from R4.
Ten profile cases and two native graphics controls passed on the exact new
library, with no GPU fault-counter delta and the parent cache UUID preserved.

Use the [FEX preset and reduced configuration](../docs/investigations/re4-auto-profile-20261018.txt).
Of the submitted 16 entries, 15 can leave the manual environment field with
the new driver and selected preset. `VKD3D_SHADER_CACHE_PATH` stays in the
launcher to preserve the existing cache. The 2 GiB limit is disk space,
not reserved RAM. The final preset's import/selection was not confirmed.

## Game evidence and remaining limits

RE4 reached actual gameplay with the preceding REEngine driver and corrected
Wrapper/launcher settings. The user resolved the latest opening failure by
removing the Shader Model override inherited from the container. FUSE scans
were mitigated by the empty `natives/STM/.ciopfs` marker and a local mirror.
Read [startup and performance](../docs/investigations/re4-startup-performance-20261018.md)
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

Updated 2026-10-16. [Quasar v0.4.4](../packages/quasar940-adrenotools/quasar4-memory-throughput-20261016/README.md)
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

[Evidence](../data/devices/SM-S926B/2026-10-16-memory-throughput/README.md)
· [Memory and performance report](../docs/investigations/memory-throughput-20261016.md)
· [BC1/material review](../docs/investigations/bc1-material-review-20261016.md)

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
See the [runtime report](../docs/investigations/own-bcn-runtime-20261015.md).

[Roadmap](../ROADMAP.md) · [Versions and legacy](VERSIONS.md)
