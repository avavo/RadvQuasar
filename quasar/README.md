# Quasar

Active engineering module for the experimental Xclipse940 / Exynos2400 backend.
Former module name: `radv-xclipse940`. Historical builds and evidence keep their
original names and hashes outside this active source directory.

See the [repository overview](../README.md), [current status](../PORT_STATUS.md)
and [build guide](BUILDING.md).

Milestone [0.2.3 (Cuphead visual)](../docs/investigations/cuphead-0.2.3/README.md) is fixed in the driver (0024, package visual5).
Current work is **0.2.5 geometry**, test package geom2 = visual5 + revised 0025:
[9/9 DXVK probes, 10/10 geometry, 220/220 Quasar regression](../data/devices/SM-S926B/2026-10-04-geometry-0025-closure-16/RESULTS.md).
Multi-stream GS and large instanced tess+GS fixed by 8-byte LDS alignment.
No local game validation with geom2 this session; external RDR2 FAIL, cause OPEN.
Vulkan 1.4 measured; 227-extension contract OPEN (223 ICD / 209 Wrapper).
Use the [technical index](docs/README.md), [scripts](scripts/README.md),
[probes](tools/README.md) and [tests](tests/README.md). Old bring-up narratives
have moved to [archive/documentation](../archive/documentation/README.md).

## Graphics driver (RADV + ACO)

The working graphics ICD is Mesa `e1f3f372` (26.3.0-devel) plus the patch
series in [`radv-integration/mesa-26.3-devel/`](radv-integration/mesa-26.3-devel/README.md)
(0001–0022; 0023 hang workaround and 0024 Samsung driverID under the Winlator Wrapper are proposals, shipped together in package visual5). It does not use the Quasar compiler: shaders go through ACO.
Evidence and the per-milestone account are in
[`docs/graphics-evidence.md`](docs/graphics-evidence.md); the 940's register
layout, field by field, is in
[`docs/register-layout-audit-20260927.md`](docs/register-layout-audit-20260927.md).

Graphics tools in this module:

- `tools/vk-scenes.c` — Level 1 battery (57 scenes), run identically through
  Samsung's driver and the ICD; `scripts/compare-scenes.py` diffs the results
  byte for byte. Shaders: `tests/graphics/scenes/`.
- `tools/vk-triangle-offscreen.c` — guarded-readback triangle harness.
- `tools/vk-geom-probe.c` — ten GS/XFB/tessellation/DrawAuto/query cases;
  shaders in `tests/graphics/geom/`, limits in the 0025 report.
- `tools/vk-triangle-context-matrix.c` — per-iteration `VkDevice` lifetime.
- `tools/android-amdgpu-ib-capture.c` — rootless DRM interposer for IBs/BOs;
  `scripts/pm4-dump.py`, `scripts/pm4-state-diff.py` and
  `scripts/mgfx-names.py` decode captures with the 940's physical names.
  BO tracking now distinguishes DRM file descriptors and reused mmap offsets;
  `scripts/gfx11-disasm.py` is a partial exploratory decoder, not an ISA oracle.
- `docs/level2-20260929/tools/` — AHardwareBuffer/dma-buf probes used for the
  GameNative/Winlator Wrapper path.

## Layers (Quasar compute backend)

- Mesa SPIR-V frontend and canonical NIR: `sgpu_nir_frontend.c`.
- Restricted semantic lowering: `sgpu_nir_lower.c`; exact observed cases only.
- Xclipse IR: `sgpu_xir.c/.h`; byte offsets and resource contract, fail-closed.
- Native profile encoder: `sgpu_program.c`; opaque capture-derived forms.
- Reusable CPU program and checked binding contract: `sgpu_pipeline.c`;
  used by the NIR Android client and verified with repeated GPU dispatches.
- SPIR-V/NIR pipeline constructor: `sgpu_pipeline_nir.c`; owns temporary NIR
  and returns the CPU pipeline. The borrowed-NIR variant accepts caller-owned
  canonical NIR for the future RADV hook and copies only validated XIR/program
  state. GPU dispatch adapter: `sgpu_pipeline_dispatch.c`.
- Submission/resource lifecycle: `sgpu_submit.c`; actual Samsung SGPU UAPI.
- Persistent pipeline adapter: `sgpu_pipeline_session.c`; owns the uploaded GPU
  copy independently of the CPU pipeline. NIR scalar SSBO[16] += 1 is verified
  across repeated dispatches without CPU feedback. Program rebind and isolated
  data BO/descriptor/BO-list rebind are verified after fence completion.

The legacy SPIR-V parser remains an independent comparison path. Introducing
XIR does not imply arbitrary offsets, generic ISA lowering or a complete Vulkan
driver. Hardware names and ABI identifiers are not Quasar branding.

## Source layout

`include/`, `src/`, `tools/`, `tests/`, `scripts/`, `profiles/`, `compat/`
and `docs/` retain their technical roles. Existing Meson project name is now
`quasar`; PowerShell/NDK scripts are the validated build route for the probes
and restricted NIR client. Meson does not yet provide the complete NIR build.

NIR, SGPU compute, fences and readbacks have evidence in the repository.
Historical notes saying those were untested describe their original dates.
The RADV 920 audit and current boundary are documented in
[`2026-09-19-radv-integration-01`](../data/devices/SM-S926B/2026-09-19-radv-integration-01/RESULTS.md).
The audited fork's complete Android RADV ICD also builds on the host; use
`scripts/build-jim-radv-reference.ps1`. The three-patch overlay in
`radv-integration/` keeps the shadow compiler and adds the opt-in
`RADV_QUASAR_INSTALL=1` path. The exact resulting ICD was loaded on the S926B:
RADV installed the Quasar shader, submitted it through a Vulkan command buffer
and produced the expected 64-lane two-SSBO result with intact guards. The
supported ABI remains deliberately narrow and fails closed outside it. The
current endpoint adds the principal integer ALU, 3–4 VGPR real allocation,
three descriptors with sparse binding preservation, and TGID.x over an
eight-workgroup grid. See the
[`P5 compute closure`](../data/devices/SM-S926B/2026-09-20-p5-final-01/RESULTS.md).
