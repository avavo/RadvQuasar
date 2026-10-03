# Command Processor

> Documento histórico preservado na reorganização de 2026-10-03.
> Para o estado vigente, consultar [estado atual](../../../docs/current-status.md).

**Status (updated 2026-09-07):** a bounded custom compute submission and memory
effect are demonstrated on SM-S926B. The original probe described below remains
an intentional no-submit control.

See the [current status](../status/30-current-status-2026-09-07.md) and the [raw CS report](../../../data/devices/SM-S926B/2026-09-07-cs-01/RESULTS.md).

## Purpose

The supplied `sgpu_raw_probe.c` intentionally stops before command submission and
remains a no-submit control. A new, separate `sgpu-cs-probe.c` submits a known
IB and validates a fence plus a BO readback; it does not replace the old evidence.

The Samsung UAPI nevertheless exposes an AMDGPU-derived command-stream interface. `drm_amdgpu_cs_in` carries a context ID, BO-list handle, chunk count, flags, and a pointer to chunks. `drm_amdgpu_cs_chunk` identifies an IB, fence, dependency, sync object, BO-handle, or timeline operation. `drm_amdgpu_cs_chunk_ib` carries a virtual address, byte size, IP type, IP instance, ring, and flags such as secure, preempt, cache synchronization, performance counter, and SQ thread trace.

| Evidence | What it establishes | What it does not establish |
| --- | --- | --- |
| UAPI `DRM_IOCTL_AMDGPU_CS` definition | A command submission contract exists in the source interface. | That the SGPU accepts every upstream AMDGPU packet or flag. |
| UAPI IB/chunk structures | The shape of a possible submission path. | The packet encoding placed inside an IB. |
| Observed GFX/COMPUTE ring masks `0xf` and `0x7` | Ring availability was reported by `HW_IP_INFO`; COMPUTE ring 1 was then used successfully for one shader. | That other rings or workloads are safe. |
| `sgpu_raw_probe` | Memory and VA prerequisites worked. | Any GPU command executed. |
| `libdrm_sgpu.so` symbols | Wrappers for `amdgpu_cs_submit` and `sgpu_cs_submit` exist in the vendor library. | ABI compatibility or safe use outside its intended runtime. |

## Required next evidence

Those prerequisites are now recorded and the minimum `WRITE_DATA`/fence path is
closed. The next evidence is shader-program relocation and dispatch metadata;
opaque whole-stream replay remains out of scope.

## References

[1]: https://registry.khronos.org/vulkan/specs/1.3-extensions/html/ "Vulkan API specification"
[2]: https://source.android.com/docs/core/architecture/vndk/linker-namespace "Android linker namespaces"
