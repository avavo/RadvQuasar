# Quasar — experimental Vulkan backend for Samsung Xclipse 940

> Documento histórico preservado na reorganização de 2026-10-03.
> Para o estado vigente, consultar [estado atual](../../../docs/current-status.md).

Quasar is an evidence-driven, experimental GPU backend for Xclipse 940 / Exynos
2400. Former project name: RadvXclipse. It is not a production Vulkan ICD.

## Current state (2026-10-01)

**Latest SM-S926B game tests:** Winlator Ludashi starts Cuphead DX11/x64 and
GTA SA DX9/x86 with Quasar 0018, but screenshots show corruption and both
log `VK_ERROR_DEVICE_LOST`. Samsung controls have no device loss in captured
windows and no artifacts according to the user. This is not stable-gameplay
or global compatibility PASS. Proton 11 ARM64EC and DXVK 2.3/2.3.1 GPLAsync
differ from the earlier GameNative runtime; both Ludashi backends use auto/BCn=3.
All-buffer logs preserved locally; private raw logs are not published.
Cuphead diag1 also failed: the first recorded fault is a ~5 s syncobj wait
timeout. Memory pressure was observed, but a game leak/root cause is unproven.
Visual corruption is constant according to the user, a separate open symptom.
[A/B evidence, screenshots and hypotheses](../../../data/devices/SM-S926B/2026-10-01-winlator-games-05/RESULTS.md).

**Current series: 0001–0019.** A native reproducer exposed wrong descriptor
pool exhaustion reporting and a resulting null-set CPU crash in the installed
BCn layer. 0019 fixes classification, failure cleanup and arena size; preserves
real fragmentation. Wrapper + explicitly activated BCn: 40 correct readbacks,
4 rounds, 256 MiB extra. Regression: 220/220 vs 0018, 210/220 vs Samsung.
This is **not proof of a Cuphead/GTA hang or visual fix**. Game validation of
0019/diag2 is pending. The full v0.1.9-diag2 ZIP was sent to the S926B Download
folder for the user's next test; keep Ludashi settings, change only the ICD.
[Current evidence, memory snapshots, source and limits](../../../data/devices/SM-S926B/2026-10-01-cuphead-pool-06/RESULTS.md).

**Graphics works.** The Mesa 26.3-devel RADV port with the patch series
0001–0016 was measured on the SM-S721B (Galaxy S24 FE) and the SM-S926B
(Galaxy S24 Plus), the same Exynos 2400 / `s5e9945` SoC. Built from this
repository alone, it reproduces the same results on both:

- **Level 1:** a 57-scene battery (`quasar/tools/vk-scenes.c`: textures,
  depth/stencil, blending, MSAA, indexed/instanced/indirect draws, MRT, clears,
  copies, blits) gives 210/220 results byte-identical to Samsung's own driver
  run by the same binary, with the same 10 differences on both phones. Those
  10 are not driver bugs (a vertex format the stock driver lacks, out-of-range
  uint clears, ±1 LSB in blit/resolve, anisotropic filter parameters).
- **Level 2:** DX9, DX10, DX11, DX12 (vkd3d), Vulkan and OpenGL (Zink) tests
  render on screen at 60 fps in GameNative (measured on the SM-S721B), with
  the driver loaded by adrenotools. The p71e memory fix also restores
  TestD3D x86/DX9 from 1.6 to 55–60 fps with Wrapper memory set to "auto"
  on SM-S721B (Proton 10 ARM64EC, DXVK 2.7.1).
- The first-triangle variability of P6.2–P6.9 had one cause: the Samsung-only
  `CVC_*` binning block was never initialized and inherited the previous GPU
  client's state. Switching its initialization off brings the old failures
  back on both phones.

**P7.2 native 64-bit audit:** transform-feedback capture/resume fails on the
SM-S926B; four compute image/texel/null cases fail by default and pass with an
explicit wave64 subgroup. Robust/null buffers and dynamic UBO/SSBO offsets
with a non-uniform four-buffer array and indirect dispatch pass. This stage
adds probes/evidence only, not an ICD compatibility fix. Native upstream DXVK
requirements and the GameNative Wrapper path are audited separately.
[Compatibility matrix](../../../quasar/docs/dxvk-compatibility.md).

Regression remains **210/220 against Samsung stock**; **220/220 compares the
previous Quasar ICD with patch 0016**, not Quasar with stock. Triangle 10/10
per driver, ABI 9/3/0, P6 35/2/0. 32-bit/WoW64 work is deferred for this stage.

**Current series: 0001–0018.** Patch 0018 preserves the selected 32-bit GPU
VA window on FD imports, proven on SM-S926B with a real imported descriptor
heap and three GPU dispatch offsets. Descriptor matrix: 13 PASS / 1 SKIP;
0017 vs 0018: 220/220, stock vs 0018: 210/220; ABI/P6/AHB unchanged.
[Fix and evidence](../../../data/devices/SM-S926B/2026-10-01-gta-import-va32-03/RESULTS.md).
[New 0.1.8 package](../../../packages/quasar940-adrenotools/0018/README.md).

Soula's p71e memory policy is reconstructed
as patch 0017, preserving our 0016/RMILAYOUT default. Foreign dma-buf and
host-visible AHB rejection, opaque placed GPU transfers, native dma-buf
roundtrip and AHB images pass on SM-S926B. 220/220 readbacks equal to 0016,
210/220 against stock; ABI/P6 unchanged. The stripped package loads via HAL.
The measured x86 improvement is attributed to the p71e memory fix ported
in 0017; the measurement used the original p71e binary on SM-S721B.
**Stable 0017 game FPS/general Wrapper compatibility on SM-S926B remain NOT PROVEN.**
The GTA SA attempt described below is now tested and fails after initial rendering.
The original source is now published as reference, with implementation
differences documented in the [source review](../../../quasar/docs/p71e-source-review-20261001.md).
[Fix and evidence](../../../data/devices/SM-S926B/2026-10-01-p71f-memory-fix-01/RESULTS.md).

**GTA SA on SM-S926B: TESTED / FAIL.** After switching to Proton 10 ARM64EC-2
and DXVK 2.7.1 GPLAsync, 0017/r2 and now 0018 render initially but frames stop
while audio continues. DXVK info confirms `VK_ERROR_DEVICE_LOST` in two
0017 launches and three 0018 launches. A captured Samsung control keeps presenting after a D3D9
reset, without device loss in that window. The XServer Present error occurs
on both drivers. Descriptor buffers are enabled on Quasar, disabled on Samsung;
0018 also loses the device with descriptor buffers effectively disabled.
Disabling alone and explicit opaque with buffers disabled both failed.
Root cause remains OPEN. Initial FPS counters do not prove stable gameplay.
[A/B diagnosis](../../../data/devices/SM-S926B/2026-10-01-gta-sa-dxvk-info-02/RESULTS.md).

**Diagnostic build ready: Quasar-v0.1.8-diag1**, separate from production.
It records a 256-event submit/sync history and dumps on the first instrumented
failure with raw result/errno/duration, sync handles, IB addresses and source
location of queue/device loss. Enabled by default in this build, stderr/logcat.
Build/package/replay/parser checks pass; the CPU logger selftest and collector
pass on SM-S926B. GPU/ICD/GTA diagnostic execution remains **NOT TESTED**.
Synthetic selftest failures are not GPU faults. No new gameplay fix is claimed.
[Package and collection](../../../packages/quasar940-adrenotools/0018-diag1/README.md) ·
[Evidence and limitations](../../../data/devices/SM-S926B/2026-10-01-gta-diag1-04/RESULTS.md).

Open: those execution failures, stable game validation of 0018 on SM-S926B and the items in
[quasar/docs/graphics-evidence.md](../../../quasar/docs/graphics-evidence.md) §6. Not a
conformant (CTS) driver.

### Compute and the Quasar backend

Direct SGPU compute submission, GPU fence completion and CPU readback are
verified on the SM-S926B. A deliberately restricted Mesa SPIR-V → NIR path
and an independently emitted, capture-derived shader profile also run on-device.

Persistent sessions support post-fence program/data-BO rebind. More
importantly, the real Vulkan path is proved on the SM-S926B:
`Vulkan → RADV → NIR → Quasar → RADV shader upload/COMPUTE_PGM → Xclipse 940`.
With `RADV_QUASAR_INSTALL=1`, `B[id] = A[id] + 1` over two SSBOs installs
Quasar machine code (`program_installed=1`, `aco_compiled=0`) and completes
queue submit/readback with every lane correct and guards intact. The normal
ACO path remains the default and also passes.

The launch configuration is derived rather than fixed. `COMPUTE_PGM_RSRC1/2/3`
come from the register high-water marks of the program just emitted, the
user-SGPR and workgroup layout RADV published, and a named Xclipse 940
profile — so a different shader gets a different configuration. A `1×1×1`
shader emits `exec_size=64`, `num_vgprs=1` and `RSRC3=0x80000020`, against
`72`, `2` and `0x80000030` for the 64-lane one, and both run correctly.
Workgroups from 1 to 1024 invocations in X and packed `8×8×1` local IDs are
verified on device. TGID.x is measured in `s3`; an eight-workgroup grid also
executes and produces distinct checked outputs. Local Z, TGID.y/z and wave32
are refused with a named reason.
Every bit of the derivation, with its evidence status, is in
[quasar/docs/radv-quasar-abi.md](../../../quasar/docs/radv-quasar-abi.md).

This is a functional Vulkan compute slice, not a production Vulkan ICD. The
Quasar install path is opt-in and fail-closed. The proven subset includes
three set-0 SSBO bindings, sequential ALU with 3–4 VGPRs, the principal
32-bit integer operations, one VCC predicate/select and TGID.x. Unsupported
shaders do not fall back silently to ACO.

Addressing A/B is experimental: explicit points through byte offset0x20008
have been verified with resources up to256KiB. This is not proof of a complete
ISA or a generic compiler. NIR keeps its existing exact whitelist.
The P5 compute milestone is closed with its remaining limits classified;
the compute matrices (ABI `9/3/0`, P6 `35/2/0`) are re-run as a regression
check on every graphics ICD. Graphics uses RADV with ACO, not the Quasar
backend. The project also gave its Xclipse chips their own names —
**Magellan** (940, formerly "Mariner"), **Titan** (530), **Voyager** (920) —
and the driver reports `Quasar MAGELLAN Mesa 26.3.0-devel`. See
[quasar/docs/xclipse-naming.md](../../../quasar/docs/xclipse-naming.md).

- [Current status](../../../status/PORT_STATUS.md)
- [P7.2 DXVK/64-bit compatibility audit](../../../quasar/docs/dxvk-compatibility.md)
- [Graphics evidence](../../../quasar/docs/graphics-evidence.md)
- [Patch series 0001–0016](../../../quasar/radv-integration/mesa-26.3-devel/README.md)
- [SM-S926B confirmation and patch 0016](../../../data/devices/SM-S926B/2026-10-01-p71b-confirm-01/RESULTS.md)
- [Level 1 results](../../../data/devices/SM-S721B/2026-09-28-p70-level1/RESULTS.md)
- [Level 2 results](../../../data/devices/SM-S721B/2026-09-29-level2-gamenative/RESULTS.md)
- [Register layout audit](../../../quasar/docs/register-layout-audit-20260927.md)
- [P5 compute closure](../../../data/devices/SM-S926B/2026-09-20-p5-final-01/RESULTS.md)
- [Technical current-status index](../../../docs/current-status.md)
- [RADV 920 audit and integration report](../../../data/devices/SM-S926B/2026-09-19-radv-integration-01/RESULTS.md)
- [RADV installs and executes Quasar code](../../../data/devices/SM-S926B/2026-09-19-radv-quasar-install-01/RESULTS.md)
- [256KiB/bit17 evidence](../../../data/devices/SM-S926B/2026-09-14-ab-resource256-01/RESULTS.md)
- [Roadmap](../../../ROADMAP.md)
- [Build guide](../../../quasar/BUILDING.md)
- [RADV integration overlay](../../../quasar/radv-integration/README.md)

## Layout

- `quasar/`: active source, headers, scripts, tests, profiles and engineering docs.
- `archive/radv-xclipse940/build-*/`: immutable historical build snapshots.
- `archive/radv-xclipse940/deps-nir-20260907/`: existing Mesa/toolchain cache; not rebranded upstream code.
- `data/devices/`, `evidence/`, `reports/`: device evidence and dated reports.
- `vendor/`, `packages/`, `archive/`: third-party inputs and historical artifacts.
- `docs/`: engineering documentation.

Historical names, recorded commands and hashes are deliberately retained in
evidence. SGPU, Xclipse, Mesa, RADV and Samsung ABI symbols keep their actual
technical names; renaming the project does not rename hardware or upstream code.

## Build

Run from the repository root with the Android NDK available. Always choose a
new output directory for experiments.

```powershell
./quasar/scripts/build-submit-client.ps1 -SsboEncoding -OutputDirectory quasar/build-submit-local-01
./quasar/scripts/build-nir-client.ps1 -HostOnly -ConstructorTests -OutputDirectory quasar/build-nir-host-local-01
```

The NIR script reuses `quasar/deps-nir-20260907` by default; use
`-Dependencies`, `-MesaSource`, `-MesaArchive` and `-MesaBuild` to select a
different verified Mesa source/build pair.
See [BUILDING.md](../../../quasar/BUILDING.md) for device validation and limitations.
The graphics ICD is Mesa `e1f3f372` plus the patch series 0001–0016; the apply
order is in
[quasar/radv-integration/mesa-26.3-devel/README.md](../../../quasar/radv-integration/mesa-26.3-devel/README.md)
and the build in BUILDING.md.

## Evidence and licensing

An ioctl success alone is not GPU execution. Require completion, observable
readback, guards and controls; preserve raw errors and unavailable diagnostics.
See [evidence policy](../../../docs/validation-and-evidence.md).

Project code/docs retain their existing MIT license and attribution. Samsung
source, firmware and proprietary binaries retain their own licensing; see
[NOTICE.md](../../../NOTICE.md), [vendor](../../../vendor/README.md) and
[license inventory](../../../source-analysis/license-inventory.md).
