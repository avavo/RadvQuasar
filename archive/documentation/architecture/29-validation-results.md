# Validation Results

> Documento histórico preservado na reorganização de 2026-10-03.
> Para o estado vigente, consultar [estado atual](../../../docs/current-status.md).

**Current evidence index (updated 2026-09-19).** The older rows below are kept
as a historical inventory; the detailed current reports are linked here.

| New milestone | Evidence |
| --- | --- |
| BO → VA → BO list → IB → CS → GPU fence → CPU readback | [CS report](../../../data/devices/SM-S926B/2026-09-07-cs-01/RESULTS.md) |
| Samsung shader dispatch captured and independently reproduced | [Shader report](../../../data/devices/SM-S926B/2026-09-07-shader-01/RESULTS.md) |
| Output/descriptor relocation and synthesized descriptor | [Relocation report](../../../data/devices/SM-S926B/2026-09-07-relocation-01/RESULTS.md) |
| Negative controls and saved-log audits | 17 targeted tests pass in `radv-xclipse940/tests/test_cs_evidence.py`, `test_shader_evidence.py`, and `test_relocation_evidence.py` |
| Persistent program rebind after fence | [Program rebind](../../../data/devices/SM-S926B/2026-09-19-nir-rebind-gpu-01/RESULTS.md) |
| Data BO, descriptor and BO-list rebind | [Resource rebind](../../../data/devices/SM-S926B/2026-09-19-nir-resource-rebind-gpu-01/RESULTS.md) |
| Borrowed Mesa NIR boundary suitable for RADV | [RADV integration report](../../../data/devices/SM-S926B/2026-09-19-radv-integration-01/RESULTS.md) |
| RADV 26 Android ICD with Quasar shadow compiler linked | [shadow build](../../../data/devices/SM-S926B/2026-09-19-radv-shadow-build-01/RESULTS.md) |
| Direct NIR-program bridge followed by S926B execution | [bridge GPU](../../../data/devices/SM-S926B/2026-09-19-radv-shadow-bridge-gpu-01/RESULTS.md) |
| Vulkan app → RADV → NIR → Quasar binary/config → queue submit/wait → exact 64-lane readback | [RADV/Quasar install](../../../data/devices/SM-S926B/2026-09-19-radv-quasar-install-01/RESULTS.md) |

The current consolidated status is [current-status.md](../../../docs/current-status.md).

## Historical inventory

This document is a results index, not a claim that all planned milestones have passed. It records the strongest evidence currently extracted from the supplied package.

| Milestone | Current state | Evidence status |
| --- | --- | --- |
| Platform identity | SM-S721B (`r12s`), `erd9945`, `s5e9945`; SGPU node at `/dev/dri/renderD128`. | Confirmed from device logs. |
| Kernel/UAPI | `sgpu_drm.h`, SGPU driver tree, s5e9945 Device Tree, IOMMU and DMA-BUF paths inventoried. | Confirmed by source; runtime correlation pending. |
| Android loader | System loader and vendor ICD paths are present; Termux sees only llvmpipe. | Confirmed for observed process. |
| GPU enumeration | DRM probe identifies MGFX family `147`, device `0x73a0`; Vulkan vendor `0x144d` is not visible in Termux namespace. | Confirmed for separate paths. |
| Memory/VM | 64 KiB GTT BO, CPU mmap/touch, VA map/unmap and close succeeded. | Confirmed for capture. |
| Queue inventory | One GFX and one COMPUTE IP instance reported; ring masks `0xf` and `0x7`. | Confirmed for capture; no submit. |
| Firmware metadata | SGPU `2.23.0`, RTL `0x4ea15`, component versions recorded. | Confirmed for capture. |
| Compute execution | This was not demonstrated in the initial supplied probes. Later dated reports prove restricted direct SGPU compute. | Historical row; superseded by current index. |
| ISA | No instruction format was decoded in the initial inventory. Later capture-derived emitters prove only explicit forms. | Historical row; not a generic ISA claim. |
| Compiler | No backend existed in the initial inventory. A restricted NIR→XIR→emitter path now exists. | Historical row; not a generic compiler. |
| Vulkan | Instance and pipeline metadata probe exists; no independent target-device execution path. | Partial observation only. |
| Layers | No diagnostic layer proven on Samsung ICD. | Not started. |
| Driver | No independent Vulkan driver feature demonstrated. | Not started. |

## Interpretation rule

A row can move to “confirmed” only when the repository contains an evidence report that proves the exact milestone. The existence of planned directories, initializers, capability queries, pipeline creation, or buildable stubs does not change this table.

## References

[1]: https://quickshare.samsungcloud.com/cN3RdfqvjU6y "Quick Share archive supplied for Xclipse Open Project analysis"
[2]: https://registry.khronos.org/vulkan/specs/1.3-extensions/html/ "Vulkan API specification"
