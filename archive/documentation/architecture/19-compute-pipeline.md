# Compute Pipeline

> Documento histórico preservado na reorganização de 2026-10-03.
> Para o estado vigente, consultar [estado atual](../../../docs/current-status.md).

**Status (updated 2026-09-07):** a controlled Samsung compute dispatch was
captured, then reproduced by a project-owned submit probe with fence and readback.
This proves one shader path on SM-S926B, not an independent compiler or Vulkan
driver.

See [shader evidence](../../../data/devices/SM-S926B/2026-09-07-shader-01/RESULTS.md)
and [relocation evidence](../../../data/devices/SM-S926B/2026-09-07-relocation-01/RESULTS.md).

The new Etapa 4 evidence corrected the process name and found the supported Photo Remaster path. `com.samsung.android.photoremasterservice:photoremasterservice` loaded `vulkan.samsung.so`, `libdrm_sgpu.so`, `libOpenCL.so`, and `libSGPUOpenCL.so`, with FDs for `/dev/dri/renderD128` and `/dev/dri/card0`. The OpenCL library exposes context and queue creation, buffers/images, program and kernel creation, `clEnqueueNDRangeKernel`, `clEnqueueTask`, `clFlush`, `clFinish`, events, barriers, and `clEnqueueReadBuffer`.

During an observed Photo Remaster operation, the SGPU runtime was reported active, frequency observations changed from 252000 to 500000, and the service continued to hold SGPU DRM FDs. This establishes a strong correlation between a real vendor workload and SGPU activity. It does not identify the exact kernel, prove a successful submit, or prove a validated buffer transition.

| Required step | New evidence | Status |
| --- | --- | --- |
| Reach the production stack | Photo Remaster service loads Vulkan, libdrm, and SGPU OpenCL. | Confirmed path |
| Allocate a resource | Previous 64 KiB GEM/BO probe exists. | Partial; CPU/GTT path only |
| Record a dispatch | Samsung reference captured `DISPATCH_DIRECT` on COMPUTE ring 1; independent IB reproduced it. | Confirmed for one program |
| Submit | Project probe uses `DRM_IOCTL_AMDGPU_CS`; raw return, seqno and context recorded. | Confirmed for tested path |
| Synchronize | `WAIT_CS` fence and CACHESYNC precede CPU readback. | Confirmed for tested path |
| Validate readback | One SSBO word changed; controls/guards pass. | Confirmed for tested program |

The minimum compute claim for this one program is:

`BO before → real submit → GPU execution → fence/event → BO after/readback → recovery`

A line such as `compute pipeline ok`, an exported symbol, active frequency, or a vendor workload correlation is not sufficient. The next safe milestone is program/metadata separation and relocation, followed by a shader variant produced through the Samsung path. ACO/RADV work waits for that correlation.

## References

[1]: ../../../reports/new-results-analysis.md "Analysis of the new results package"
[2]: ../../../reports/5-dois-meios-essenciais.md "Five essential discoveries"
[3]: https://registry.khronos.org/OpenCL/specs/3.0-unified/html/OpenCL_API.html "OpenCL API specification"
