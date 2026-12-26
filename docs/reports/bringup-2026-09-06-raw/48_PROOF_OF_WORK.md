# RADV Xclipse 940 — Proof of Work

## What is proven
- Samsung Xclipse 940 device exposes `/dev/dri/renderD128` under `sgpu`.
- `/vendor/lib64/libdrm_sgpu.so` can be loaded in the successful diagnostic path.
- `amdgpu_device_initialize()` succeeds.
- GPU query returns DRM 3.42.0, GPU ID `0x73a0`, family `147`.
- `amdgpu_cs_ctx_create/free` succeeds.
- DMA-Heap allocation succeeds.
- The kernel has Samsung IOMMU/SMMU support.
- The S5E9945 DTS defines a dedicated `system-secure-gpu_buffer` heap using a secure carveout with `protection_id = 9` and 64 KiB alignment.
- Static analysis shows the SGPU library uses an AMDGPU-like DRM/libdrm ABI.

## What is not proven
- successful BO import
- real GPU virtual-address mapping
- command submission
- execution of PM4
- successful shader execution
- RADV actually running in Eden
- exact ACO target
- exact Xclipse ISA compatibility
- swapchain/WSI compatibility

## Current blocker
`amdgpu_bo_import()` returned `-1` after DMA-Heap allocation.

## Recommended order
Memory/BO -> VA/VM -> CS -> sync -> shader/ISA -> Eden/WSI.
