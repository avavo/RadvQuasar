# Vulkan Mapping

> Documento histórico preservado na reorganização de 2026-10-03.
> Para o estado vigente, consultar [estado atual](../../../docs/current-status.md).

**Status (updated 2026-09-07):** the standalone Vulkan reference executed a
controlled dispatch through the Samsung ICD, with a VkFence and readback. The
independent DRM probe reproduced the captured shader, but no independent Vulkan
ICD or RADV device path exists yet.

Evidence: [Samsung reference](../../../data/devices/SM-S926B/2026-09-07-shader-01/RESULTS.md).

The supplied Vulkan probe uses no SDK headers. It loads `libvulkan.so`, creates a `VkInstance`, enumerates physical devices, selects vendor `0x144d` if visible, searches for `VK_KHR_pipeline_executable_properties`, creates a minimal device and compute pipeline from embedded SPIR-V, and queries executable properties, statistics, and internal representations.

The probe does **not** retrieve a device queue, record a command buffer, call `vkCmdDispatch` or `vkCmdDraw`, submit work, wait for a fence, or read back a result. Consequently, `compute pipeline ok` means that pipeline creation returned success; it does not mean that a compute workload executed.

| Vulkan layer | Supplied evidence | Current interpretation |
| --- | --- | --- |
| Loader open | `libvulkan opened` | The process opened the loader visible to its namespace. |
| Instance | `instance ok` | Instance creation worked for that loader. |
| Physical devices | One device: `llvmpipe`, vendor `0x10005`. | Software Vulkan was visible. |
| Samsung selection | `0x144d` not visible. | The observed process did not reach the Samsung ICD. |
| Pipeline executable extension | Not reached on the Samsung path. | Availability remains unproven through the correct bridge. |
| Queue/dispatch/readback | Reference program calls queue submit, fence wait and mapped readback; independent probe uses DRM. | Confirmed only for Samsung ICD reference; not RADV. |

## Mapping priorities

The Samsung ICD reference has now crossed the first executable milestone. The
remaining Vulkan work is an independent loader/ICD path that selects the device,
retrieves a queue, dispatches a bounded buffer, synchronizes, and validates
readback without depending on Samsung's compiled program. Images, textures,
rendering, presentation, pipeline cache, and layers should follow from evidence
rather than from the existence of API entry points.

## References

[1]: https://quickshare.samsungcloud.com/cN3RdfqvjU6y "Quick Share archive supplied for Xclipse Open Project analysis"
[2]: https://registry.khronos.org/vulkan/specs/1.3-extensions/html/ "Vulkan API specification"
