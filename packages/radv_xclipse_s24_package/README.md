# RADV-Xclipse: Native Mesa RADV Vulkan Driver for Samsung Xclipse 940 (Galaxy S24)

## Package Overview

This package contains the **genuine Mesa RADV Vulkan driver** (`libvulkan_radeon.so`, ~19.5 MB) compiled directly from the Mesa source tree with full native integration for Samsung Xclipse GPUs (SGPU KMD on Exynos 2400 / Galaxy S24).

It also includes the deterministic Android HAL adapter (`vulkan.radv_eden.so`), the C++ runtime (`libc++_shared.so`), and two standalone verification probes for physical testing.

```
radv_xclipse_s24_package/
├── bin/
│   ├── vk_radv_probe        (Full Vulkan RADV test probe: instance, device, BO, map, CS, fence)
│   └── test_standalone      (Low-level SGPU DRM, libdrm_sgpu, DMA-heap probe)
├── etc/
│   └── radv_xclipse.json    (Vulkan ICD manifest pointing to libvulkan_radeon.so)
├── hw/
│   └── vulkan.radv_eden.so  (Android HAL module with zero fallback to vulkan.samsung.so)
├── lib/
│   ├── libvulkan_radeon.so  (Real Mesa RADV driver - 19.5 MB, statically linked libdrm)
│   └── libc++_shared.so     (Android NDK AArch64 C++ runtime)
├── scripts/
│   ├── verify.sh            (Automated test runner for Samsung Galaxy S24)
│   ├── install_eden.sh      (Setup script for Eden, Winlator, and Termux)
│   └── probe_sgpu.sh        (Kernel and sysfs hardware probe)
├── meta.json                (Driver metadata and architectural parameters)
├── vulkan.radv_eden.so      (Top-level copy for Winlator/Eden custom driver loaders)
└── README.md                (This file)
```

---

## Architectural Profile & Hypotheses

### Ground Truth from Physical S24
* **DRM Render Node:** `/dev/dri/renderD128` -> `platform/22200000.sgpu`
* **Driver Name:** `sgpu` (`compatible = samsung-sgpu,samsung-sgpu`)
* **Memory Management:** Samsung SMMU / HTU IOMMU in path
* **Firmware:** `sgpu_fw_version = 2.23.0`, `sgpu_rtl_cl_number = 0x0004ea15`
* **Topology:** 12 CUs active, 2 SIMD/CU, 2 Shader Arrays, 1 Shader Engine, Wavefront size 64

### Architectural Hypothesis
* **Primary Hypothesis:** `GFX10_3 / CHIP_VANGOGH`
  * Matches Exynos 2400 SGPU CP microcode (`me=23`, `mec=26`, `pfp=28`, `rlc=47`).
  * Avoids RDNA3 (`GFX11`) `VOPD` (dual-issue) instructions and attribute ring layouts that cause illegal instruction faults on GFX10 microcode.
  * Preserves hardware Ray Tracing BVH instruction support and Fragment Shading Rate (`VK_KHR_fragment_shading_rate`).
* **Runtime Hypothesis Override:**
  If desired, you can test alternative GFX levels on the physical device without recompiling:
  * `export RADV_SGPU_GFX_LEVEL=10_1` (Tests GFX10.1 / CHIP_NAVI10)
  * `export RADV_SGPU_GFX_LEVEL=10_3` (Default hypothesis / CHIP_VANGOGH)
  * `export RADV_SGPU_GFX_LEVEL=11`   (Tests GFX11 / CHIP_NAVI33)

---

## Format Policies
* **BC1–BC7 (Desktop DXT formats):** Strictly disabled (`textureCompressionBC = false`). Feature flags zeroed in format queries.
* **ASTC LDR:** Enabled natively (`textureCompressionASTC_LDR = true`).
* **ETC2:** Enabled natively (`textureCompressionETC2 = true`).

---

## DMA-Heap Workaround for Host-Visible Memory
* SGPU KMD returns `-EACCES` (-13) when userspace attempts direct `mmap()` on render node BO handles.
* The driver automatically detects SGPU and allocates host-visible memory via `/dev/dma_heap/system-uncached` (or `/dev/dma_heap/system`), mmaps the DMA-buf FD for CPU access, and imports it into SGPU via `ac_drm_bo_import` (`AMDGPU_BO_HANDLE_TYPE_DMA_BUF_FD`).

---

## Safety Submission Gate
* During bring-up, command buffer submission to the SGPU KMD is gated by default to avoid kernel panics or GPU freezes on physical devices.
* To execute real command submissions on the GPU:
  ```sh
  export RADV_XCLIPSE_ENABLE_SUBMIT=1
  ```

---

## Testing Instructions (Physical Samsung Galaxy S24)

### 1. Push Package to Device via ADB
```bash
adb push radv_xclipse_s24_package /data/local/tmp/radv
adb shell "chmod -R 755 /data/local/tmp/radv"
```

### 2. Run the Verification Suite
```bash
adb shell
cd /data/local/tmp/radv
sh scripts/verify.sh
```

### 3. Run Individual Tests
To run the direct Vulkan probe with full output:
```bash
cd /data/local/tmp/radv
export LD_LIBRARY_PATH=/data/local/tmp/radv/lib:$LD_LIBRARY_PATH
./bin/vk_radv_probe ./lib/libvulkan_radeon.so
```

To run with real command submission enabled:
```bash
export RADV_XCLIPSE_ENABLE_SUBMIT=1
./bin/vk_radv_probe ./lib/libvulkan_radeon.so
```

### 4. Eden / Winlator Integration
* Copy `vulkan.radv_eden.so`, `libvulkan_radeon.so`, and `libc++_shared.so` into your Eden or Winlator custom driver path (or execute `sh scripts/install_eden.sh`).
* Set `VK_ICD_FILENAMES=/data/local/tmp/radv/etc/radv_xclipse.json`.
