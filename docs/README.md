# Quasar documentation

## Current project status

The current source profile is [Quasar v0.4.9T](../status/STATUS.md), based on
Mesa 27.0.0-devel. The Android arm64 release build and two-entry ZIP are
recorded. T has not been installed or tested on a device. The earlier Q debug
build reached RDR1's first-run privacy screen; neither final S nor T has been
device-validated.

See the [T build record](../quasar/radv-integration/vendored-mesa-v049t/build-validation.json)
and [release ZIP](../dist/RADV_QUASAR_v0.4.9T.zip).

The current [BCn configuration guide](bcn-configuration.md) documents the
Quasar driver default, RAM profile and explicit ASTC 12×12 option. The
[RDR2 regression review](investigations/rdr2-reinicio-jim-20261212.md)
separates the watchdog reset from the reported BC7 color issue and records
which changes still lack a post-fix game run. See also the
[FauxVkTest/profile comparison](investigations/faux-comparacao-20261212.md),
[versions](../status/VERSIONS.md), [device evidence](../data/devices/README.md)
and [investigation index](investigations/README.md).

## Selected historical work

The 19 October [ASTC optimization](investigations/astc-optimization-20261019.md)
reuses BC5 palette/weight work and BC7 endpoint/projection calculations.
1,310,720 BC5 and 65,792 BC7 host blocks matched prior output; Arm decoding
and SPIR-V validation passed. It was not tested on the GPU.

The [BC6H→ASTC HDR prototype](investigations/bc6h-astc-hdr-prototype-20261019.md)
passed host checks and 3,585 device compute cases. Native HDR sampling remains
unvalidated, and the prototype does not add a runtime selector or driver ZIP.

The source also retains the [r9 port-contract review](investigations/port-contract-r9-20261019.md):
PM4 remapping rewrite, eleven shared geometry decisions, DCC/MSAA gate and two
unused macros removed. Its 4,981,600 host pairs and 33,600 r8 controls passed;
device validation and provenance claims remain limited. The [r8 review](investigations/port-policy-residuals-r8-20261019.md)
records two rewritten integrations and 33,600 host pairs, with no current-device
validation. The [r7 schema round](investigations/port-policy-schema-r7-20261019.md)
records explicit schemas and generated dispatch/exports; lexical comparisons do
not establish exclusive authorship.

The 19 October [optional BC7→ASTC 8×8 path](investigations/bc7-astc8-option-20261019.md)
uses `QUASAR_BC7_ASTC_8X8=1` and remains lossy. It is separate from the named
v0.4.9M memory profiles in the current configuration guide.

## Index

| Topic | Entry |
| --- | --- |
| Current status | [Project status](current-status.md) |
| BC4–BC7 defaults, compression, RGB9E5 and aliasing | [BCn configuration](bcn-configuration.md) |
| RDR2 reset and texture regressions | [December review](investigations/rdr2-reinicio-jim-20261212.md), [historical Vulkan evidence](investigations/rdr2-vulkan/README.md) |
| FauxVkTest profiles | [December comparison](investigations/faux-comparacao-20261212.md) |
| DXVK 3.2.1 / VKD3D-Proton 3.2 | [Device capability probes](../data/devices/SM-S926B/2026-12-13-dxvk-vkd3d-compatibility/README.md) |
| Mesa refresh and RE9 variants | [30 October refresh](investigations/mesa-refresh-20261030.md) |
| RDR2 `ERR_GFX_D3D_DEFERRED_MEM` | [2 November report](investigations/rdr2-memory-regression-20261102.md) |
| Vulkan extensions and extensions3/250 | [Contracts](../quasar/docs/vulkan-extensions.md), [expansion notes](../quasar/docs/vulkan-extension-expansion.md), [extension results](../data/devices/SM-S926B/2026-10-06-vulkan-extensions-37/RESULTS.md) |
| Cuphead/perf6 | [Causal A/B](../data/devices/SM-S926B/2026-10-06-cuphead-name-35/RESULTS.md), [perf6-r2 package](../packages/quasar940-adrenotools/perf6-r2/README.md) |
| Perf6-r1 | [Audit/results](../data/devices/SM-S926B/2026-10-06-perf6-audit-34/RESULTS.md), [package](../packages/quasar940-adrenotools/perf6-r1/README.md) |
| ASTC sampling and quality | [Device controls and limits](../data/devices/SM-S926B/2026-10-05-astc-device-32/RESULTS.md) |
| Geom8/internal BCn | [Integration](../quasar/radv-integration/mesa-26.3-devel/bcn-decode-20261005/README.md), [540 cases](../data/devices/SM-S926B/2026-10-05-bcn-0030-28/RESULTS.md) |
| RDR2 performance/perf1 | [Measurements and limits](../data/devices/SM-S926B/2026-10-05-performance-0031-29/RESULTS.md), [separate A/B](../packages/quasar940-adrenotools/perf1/README.md) |
| RDR2 geom7 vs. lt2 | [Guard and marker differences](investigations/rdr2-vulkan/geom7-vs-lt2.md) |
| Geom2 / geometry | [0025](../quasar/radv-integration/mesa-26.3-devel/geometry-ngg-only-20261004/README.md), [native closure](../data/devices/SM-S926B/2026-10-04-geometry-0025-closure-16/RESULTS.md) |
| RDR2 older captures | [Vulkan investigation](investigations/rdr2-vulkan/README.md), [hang/reset capture](../data/devices/SM-S926B/2026-10-05-rdr2-diag1-20/RESULTS.md) |
| RDR2 diag3 / Xclipse 920 comparison | [Capture limits](../packages/quasar940-adrenotools/rdr2-diag3/README.md), [build/control record](../data/devices/SM-S926B/2026-10-05-rdr2-diag3-capture-22/RESULTS.md) |
| BC1–BC3 native review | [120 exact pairs](../data/devices/SM-S926B/2026-10-04-bcn-native-closure-18/RESULTS.md), [experimental layer](../packages/bcn-layer/EXPERIMENTAL.md) |
| Geom3 / experimental BCn | [Companion activation](../packages/quasar940-adrenotools/geom3/README.md), [compute results and interrupted matrix](../data/devices/SM-S926B/2026-10-04-geom3-bcn-19/RESULTS.md) |
| Cuphead 0.2.3 | [Investigation](investigations/cuphead-0.2.3/README.md), [results](../data/devices/SM-S926B/2026-10-03-cuphead-bcn-layer-14/RESULTS.md) |
| Repository structure | [Layout](repository-layout.md) |
| Module technical references | [Quasar docs](../quasar/docs/README.md) |
| Build and Mesa integration | [Build guide](../quasar/BUILDING.md), [historical Mesa series](../quasar/radv-integration/mesa-26.3-devel/README.md) |
| Device results | [Device index](../data/devices/README.md) |
| References and evidence policy | [References](references/README.md), [validation policy](validation-and-evidence.md) |
| Architecture and maintenance history | [Architecture](architecture/README.md), [history](history/README.md), [audit](maintenance/2026-10-03-repository-audit.md) |

Dates and directory names identify experiments. Historical results remain
preserved, including negative results, and must not be transferred to a
different build. The [status page](../status/STATUS.md) is authoritative for
the current source and validation scope.
