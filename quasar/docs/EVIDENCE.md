# Hardware evidence

For the latest source/binary audit, exact hashes, corrected Vulkan ID and the
distinction between DRM wave size 32 and stock Vulkan wave size 64, see
[LOCAL_FINDINGS.md](LOCAL_FINDINGS.md). The memory/VM capture already contains
successful map/unmap; this is not evidence of GPU execution.

The profile in this repository is derived from device-side captures supplied during the Xclipse investigation.

## DRM

The S24 exposed `/sys/class/drm/renderD128` as a device backed by the Samsung `sgpu` platform driver. The corresponding render node was `/dev/dri/renderD128`.

## Device-tree

The observed compatible string was `samsung-sgpu,samsung-sgpu`, with the device node at `/sgpu@22200000`.

## Vulkan

The captured Vulkan JSON reported:

- Samsung proprietary Vulkan driver
- 12 active compute units
- 1 shader engine
- 2 shader arrays per engine
- 2 SIMD units per compute unit
- wavefront size 64

The capture also reported support for AMD shader-core properties and buffer device address.

## Userspace SGPU layer

`libdrm_sgpu.so` exported SGPU-specific and AMDGPU-style entry points covering buffer objects, virtual-address operations, command submission, synchronization and GPU queries.

This project uses those observations only to define the integration boundary. It does not assume that every AMDGPU ABI structure or ioctl is binary-compatible until validated against the target KMD.
