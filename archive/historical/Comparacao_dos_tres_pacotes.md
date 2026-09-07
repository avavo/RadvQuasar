# Comparação dos três pacotes

## Resumo estrutural

| Pacote | Tamanho ZIP | SHA-256 do ZIP | Arquivos | Tamanho descompactado |
|---|---:|---|---:|---:|
| RADVXclipsePort.zip | 4,287,149 bytes | 35436d2228a3696bfae9ed9230c7f512a77ca208cf816e6145eef0aefa067094 | 2 | 17,947,943 bytes |
| radv_xclipse_s24_package.zip | 6,571,453 bytes | 4dc9923b7f70d0c44d3dc436b071d2cd0306499700453de3fdc1d9991c816415 | 13 | 28,788,843 bytes |
| radv-xclipse940-eden-fixed.zip | 6,493,023 bytes | d7b1bef7bf5813d7ffa1413342ecc9eedbbc2639e3991235415264acfb33882d | 3 | 28,727,699 bytes |

## Matriz de arquivos

| Arquivo | RADVXclipsePort | s24 package | 940 eden fixed |
|---|---|---|---|
| `README.md` | ausente | 4,790 B; `2ea1bef4c4fb` | ausente |
| `SHA256SUMS.txt` | ausente | 1,036 B; `42bbf755d0bd` | ausente |
| `bin/test_standalone` | ausente | 10,352 B; `259925a6975d` | ausente |
| `bin/vk_radv_probe` | ausente | 18,408 B; `45e598118802` | ausente |
| `etc/radv_xclipse.json` | ausente | 143 B; `aa10073f4dcf` | ausente |
| `hw/vulkan.radv_eden.so` | ausente | 9,944 B; `dd4bb73a4e59` | ausente |
| `lib/libc++_shared.so` | ausente | 9,236,352 B; `ab4e6c71b96b` | ausente |
| `lib/libvulkan_radeon.so` | ausente | 19,491,032 B; `a90dbca1434f` | ausente |
| `libc++_shared.so` | ausente | ausente | 9,236,352 B; `ab4e6c71b96b` |
| `libvulkan_radeon.so` | ausente | ausente | 19,491,032 B; `a90dbca1434f` |
| `libvulkan_radeon_work.so` | 17,947,640 B; `c5b6f872ffaf` | ausente | ausente |
| `meta.json` | 303 B; `014e9dbacbd7` | 1,541 B; `f1884707419d` | 315 B; `14ee1674c766` |
| `scripts/install_eden.sh` | ausente | 1,321 B; `a089d4e77d59` | ausente |
| `scripts/probe_sgpu.sh` | ausente | 810 B; `1979e9ac3c7c` | ausente |
| `scripts/verify.sh` | ausente | 3,170 B; `eb367c797927` | ausente |
| `vulkan.radv_eden.so` | ausente | 9,944 B; `dd4bb73a4e59` | ausente |

## Arquivos com conteúdo idêntico


## Conteúdo textual: `README.md`

### radv_xclipse_s24_package.zip

```text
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
```

## Conteúdo textual: `SHA256SUMS.txt`

### radv_xclipse_s24_package.zip

```text
f1884707419d8ba9b3b627e1f910239ccbf4f7c82aa18d408cdb85901d27a707  meta.json
2ea1bef4c4fb9acbf984780a1fc04c097681f2926f1c3d96f4513655e447b83c  README.md
dd4bb73a4e594fc5e90ab3dd59bde12f636f28a52a8ae87c04e359cb2bdc544c  vulkan.radv_eden.so
259925a6975d8e280466901a97eb0fe32affa19758c24f73c08e6fd4dfbc9c6e  bin/test_standalone
45e598118802278c4ab8ed983b1f0d119d5a731aebb494586c989444683f8824  bin/vk_radv_probe
aa10073f4dcf2437537542938dbce2ad62b1c5edab19fd984512687b1aad6686  etc/radv_xclipse.json
dd4bb73a4e594fc5e90ab3dd59bde12f636f28a52a8ae87c04e359cb2bdc544c  hw/vulkan.radv_eden.so
ab4e6c71b96b851de45a8a9bd86369e7dbc2130a44b3b4520564be94847910f2  lib/libc++_shared.so
a90dbca1434f8f1320f0da611d7262eb35ea80295c541962363d7fd9b94c2a2e  lib/libvulkan_radeon.so
a089d4e77d59b2490ff0c45c236aa54a6bba33b6bb169606d79ee8b03da0e8b6  scripts/install_eden.sh
1979e9ac3c7c1962cd1945b796713f332aec3e65898409060b991bfd4e673bde  scripts/probe_sgpu.sh
eb367c797927119e9b7c9f2ccf692e07c4d624d71a0df39e58a9e52c45dc9fae  scripts/verify.sh
```

## Conteúdo textual: `etc/radv_xclipse.json`

### radv_xclipse_s24_package.zip

```text
{
    "file_format_version": "1.0.0",
    "ICD": {
        "library_path": "./lib/libvulkan_radeon.so",
        "api_version": "1.3.0"
    }
}
```

## Conteúdo textual: `meta.json`

### RADVXclipsePort.zip

```text
{
  "schemaVersion": 1,
  "name": "RADV Xclipse Port",
  "description": "Radeon Vulkan driver port for Xclipse 940",
  "author": "Alvaro",
  "packageVersion": "01",
  "vendor": "Mesa3D + Xclipse",
  "driverVersion": "RADV Xclipse Port 0.1",
  "minApi": 34,
  "libraryName": "libvulkan_radeon_work.so"
}
```

### radv_xclipse_s24_package.zip

```text
{
  "project": "radv-xclipse",
  "version": "1.0.0-rc1",
  "build_date": "2026-09-04",
  "target_device": "Samsung Galaxy S24 (SM-S921B / Exynos 2400)",
  "gpu": "Samsung Xclipse 940 (SGPU)",
  "vulkan_api_version": "1.3.296",
  "mesa_base_version": "26.2.0-devel",
  "mesa_components": [
    "src/amd/vulkan (RADV)",
    "src/amd/common (ac_gpu_info)",
    "src/amd/compiler (ACO)",
    "src/compiler/nir",
    "src/vulkan/wsi"
  ],
  "architecture_hypothesis": {
    "primary": "GFX10_3 / CHIP_VANGOGH",
    "runtime_override_env": "RADV_SGPU_GFX_LEVEL (values: 10_1, 10_3, 11)",
    "kmd_driver": "sgpu (Samsung SGPU KMD)",
    "drm_node": "/dev/dri/renderD128",
    "cu_count": 12,
    "simd_per_cu": 2,
    "shader_arrays": 2,
    "shader_engines": 1,
    "wavefront_size": 64
  },
  "format_policies": {
    "textureCompressionBC": false,
    "textureCompressionASTC_LDR": true,
    "textureCompressionETC2": true
  },
  "safety_gates": {
    "submit_gate": "RADV_XCLIPSE_ENABLE_SUBMIT=1 (required to allow KMD command submission during bring-up)",
    "dma_heap_workaround": "active (/dev/dma_heap/system-uncached, /dev/dma_heap/system)"
  },
  "binaries": {
    "radv_driver": "lib/libvulkan_radeon.so (19.5 MB real Mesa RADV)",
    "hal_module": "hw/vulkan.radv_eden.so (Android HAL Vulkan 1.3)",
    "cpp_runtime": "lib/libc++_shared.so (NDK AArch64)",
    "vulkan_probe": "bin/vk_radv_probe (Vulkan discovery, BO, map, CS verification)",
    "lowlevel_probe": "bin/test_standalone (Direct DRM, libdrm_sgpu, DMA-heap probe)"
  }
}
```

### radv-xclipse940-eden-fixed.zip

```text
{
  "schemaVersion": 1,
  "name": "RADV Xclipse 940 SGPU",
  "description": "Mesa RADV experimental build for Samsung Xclipse 940 SGPU",
  "author": "RADV-Xclipse Project",
  "packageVersion": "1",
  "vendor": "Mesa",
  "driverVersion": "Mesa 26.2.0-devel",
  "minApi": 34,
  "libraryName": "libvulkan_radeon.so"
}
```

## Conteúdo textual: `scripts/install_eden.sh`

### radv_xclipse_s24_package.zip

```text
#!/system/bin/sh
#
# install_eden.sh - Setup RADV-Xclipse for Eden / Winlator / Termux Vulkan ICD
#

BASE_DIR="$(cd "$(dirname "$0")/.." && pwd)"

echo "=== RADV-XCLIPSE: EDEN / WINLATOR INTEGRATION SETUP ==="

# 1. Termux / Linux Container setup
ICD_DIR="${PREFIX:-/data/data/com.termux/files/usr}/etc/vulkan/icd.d"
if [ -d "${PREFIX:-/data/data/com.termux/files/usr}" ]; then
    echo "[*] Detected Termux environment. Installing ICD manifest..."
    mkdir -p "${ICD_DIR}"
    cat <<EOF > "${ICD_DIR}/radv_xclipse.json"
{
    "file_format_version": "1.0.0",
    "ICD": {
        "library_path": "${BASE_DIR}/lib/libvulkan_radeon.so",
        "api_version": "1.3.0"
    }
}
EOF
    echo "[+] Created ${ICD_DIR}/radv_xclipse.json"
fi

# 2. Eden / Winlator Custom Driver directory
WINLATOR_DRIVER_DIR="/sdcard/Download/radv_xclipse_driver"
mkdir -p "${WINLATOR_DRIVER_DIR}"
cp "${BASE_DIR}/vulkan.radv_eden.so" "${WINLATOR_DRIVER_DIR}/"
cp "${BASE_DIR}/lib/libvulkan_radeon.so" "${WINLATOR_DRIVER_DIR}/"
cp "${BASE_DIR}/lib/libc++_shared.so" "${WINLATOR_DRIVER_DIR}/"
cp "${BASE_DIR}/meta.json" "${WINLATOR_DRIVER_DIR}/"
echo "[+] Copied custom driver files to ${WINLATOR_DRIVER_DIR} for Winlator/Eden import"

echo ""
echo "Setup complete. Set VK_ICD_FILENAMES=${BASE_DIR}/etc/radv_xclipse.json in your app environment."
```

## Conteúdo textual: `scripts/probe_sgpu.sh`

### radv_xclipse_s24_package.zip

```text
#!/system/bin/sh
#
# probe_sgpu.sh - Inspect Samsung SGPU hardware and kernel state on S24
#

echo "=== SAMSUNG SGPU / XCLIPSE 940 HARDWARE DISCOVERY ==="

echo "--- DRM Devices ---"
ls -la /dev/dri/

echo "--- SGPU Platform Device ---"
if [ -d /sys/devices/platform/22200000.sgpu ]; then
    echo "[+] Found 22200000.sgpu"
    cat /sys/devices/platform/22200000.sgpu/modalias 2>/dev/null
    cat /sys/devices/platform/22200000.sgpu/uevent 2>/dev/null
else
    echo "[-] 22200000.sgpu not found under /sys/devices/platform/"
fi

echo "--- DMA Heaps ---"
ls -la /dev/dma_heap/

echo "--- Samsung SGPU Firmware / Debugfs (if accessible) ---"
if [ -d /sys/kernel/debug/sgpu ]; then
    ls -la /sys/kernel/debug/sgpu/
fi

echo "--- Kernel Driver Messages ---"
dmesg | grep -i sgpu | tail -n 20 2>/dev/null || true
```

## Conteúdo textual: `scripts/verify.sh`

### radv_xclipse_s24_package.zip

```text
#!/system/bin/sh
#
# RADV-Xclipse: Samsung Galaxy S24 (Xclipse 940) Verification Suite
#
# Executes both low-level and high-level Vulkan checks on device.
#

BASE_DIR="$(cd "$(dirname "$0")/.." && pwd)"
export LD_LIBRARY_PATH="${BASE_DIR}/lib:${LD_LIBRARY_PATH}"

echo "================================================================"
echo "    RADV-XCLIPSE ON-DEVICE VERIFICATION: SAMSUNG GALAXY S24     "
echo "================================================================"
echo "[*] Base directory: ${BASE_DIR}"

# 1. Device Node Inspection
echo ""
echo "[CHECK 1] Inspecting DRM render node..."
if [ -e /dev/dri/renderD128 ]; then
    echo "[+] /dev/dri/renderD128 exists"
    ls -l /dev/dri/renderD128
else
    echo "[-] /dev/dri/renderD128 NOT FOUND!"
fi

# 2. DMA-Heap Inspection
echo ""
echo "[CHECK 2] Inspecting DMA-Heap devices for host-visible BO allocations..."
if [ -e /dev/dma_heap/system-uncached ]; then
    echo "[+] /dev/dma_heap/system-uncached found"
    ls -l /dev/dma_heap/system-uncached
elif [ -e /dev/dma_heap/system ]; then
    echo "[+] /dev/dma_heap/system found"
    ls -l /dev/dma_heap/system
else
    echo "[-] No system DMA-heap found in /dev/dma_heap/"
fi

# 3. Low-Level Probe Execution
echo ""
echo "================================================================"
echo "[STEP 1] Executing Direct SGPU DRM & DMA-Heap Standalone Probe..."
echo "================================================================"
chmod +x "${BASE_DIR}/bin/test_standalone"
"${BASE_DIR}/bin/test_standalone"
STANDALONE_RET=$?
echo "[*] Standalone probe exit status: ${STANDALONE_RET}"

# 4. Full Mesa RADV Vulkan Probe Execution
echo ""
echo "================================================================"
echo "[STEP 2] Executing Full Mesa RADV Vulkan Probe..."
echo "         (vkCreateInstance -> vkEnumeratePhysicalDevices ->"
echo "          Properties -> Features -> vkCreateDevice ->"
echo "          BO Allocate via DMA-Heap -> CPU Map/Write/Readback ->"
echo "          vkCreateCommandPool -> vkAllocateCommandBuffers ->"
echo "          PM4 Barrier Recording -> vkCreateFence)"
echo "================================================================"
chmod +x "${BASE_DIR}/bin/vk_radv_probe"

# Run with submit gate active first
echo "[*] Running with safety submit gate active (no GPU IB submission):"
"${BASE_DIR}/bin/vk_radv_probe" "${BASE_DIR}/lib/libvulkan_radeon.so"
RADV_PROBE_RET=$?
echo "[*] Vulkan probe exit status: ${RADV_PROBE_RET}"

# 5. Instructions for Command Submission
echo ""
echo "================================================================"
echo "[STEP 3] Testing Real GPU Command Submission (Optional)"
echo "================================================================"
echo "If the above probes succeeded, you can test real submission to KMD:"
echo ""
echo "  export RADV_XCLIPSE_ENABLE_SUBMIT=1"
echo "  ${BASE_DIR}/bin/vk_radv_probe ${BASE_DIR}/lib/libvulkan_radeon.so"
echo ""
echo "To test alternative GFX level hypotheses (e.g. GFX10.1 or GFX11):"
echo "  export RADV_SGPU_GFX_LEVEL=10_1"
echo "  export RADV_SGPU_GFX_LEVEL=11"
echo "================================================================"
```

## Diferenças textuais entre arquivos comuns

### `meta.json`: RADVXclipsePort.zip versus radv_xclipse_s24_package.zip
```diff
--- RADVXclipsePort.zip
+++ radv_xclipse_s24_package.zip
@@ -1,11 +1,43 @@
 {
-  "schemaVersion": 1,
-  "name": "RADV Xclipse Port",
-  "description": "Radeon Vulkan driver port for Xclipse 940",
-  "author": "Alvaro",
-  "packageVersion": "01",
-  "vendor": "Mesa3D + Xclipse",
-  "driverVersion": "RADV Xclipse Port 0.1",
-  "minApi": 34,
-  "libraryName": "libvulkan_radeon_work.so"
+  "project": "radv-xclipse",
+  "version": "1.0.0-rc1",
+  "build_date": "2026-09-04",
+  "target_device": "Samsung Galaxy S24 (SM-S921B / Exynos 2400)",
+  "gpu": "Samsung Xclipse 940 (SGPU)",
+  "vulkan_api_version": "1.3.296",
+  "mesa_base_version": "26.2.0-devel",
+  "mesa_components": [
+    "src/amd/vulkan (RADV)",
+    "src/amd/common (ac_gpu_info)",
+    "src/amd/compiler (ACO)",
+    "src/compiler/nir",
+    "src/vulkan/wsi"
+  ],
+  "architecture_hypothesis": {
+    "primary": "GFX10_3 / CHIP_VANGOGH",
+    "runtime_override_env": "RADV_SGPU_GFX_LEVEL (values: 10_1, 10_3, 11)",
+    "kmd_driver": "sgpu (Samsung SGPU KMD)",
+    "drm_node": "/dev/dri/renderD128",
+    "cu_count": 12,
+    "simd_per_cu": 2,
+    "shader_arrays": 2,
+    "shader_engines": 1,
+    "wavefront_size": 64
+  },
+  "format_policies": {
+    "textureCompressionBC": false,
+    "textureCompressionASTC_LDR": true,
+    "textureCompressionETC2": true
+  },
+  "safety_gates": {
+    "submit_gate": "RADV_XCLIPSE_ENABLE_SUBMIT=1 (required to allow KMD command submission during bring-up)",
+    "dma_heap_workaround": "active (/dev/dma_heap/system-uncached, /dev/dma_heap/system)"
+  },
+  "binaries": {
+    "radv_driver": "lib/libvulkan_radeon.so (19.5 MB real Mesa RADV)",
+    "hal_module": "hw/vulkan.radv_eden.so (Android HAL Vulkan 1.3)",
+    "cpp_runtime": "lib/libc++_shared.so (NDK AArch64)",
+    "vulkan_probe": "bin/vk_radv_probe (Vulkan discovery, BO, map, CS verification)",
+    "lowlevel_probe": "bin/test_standalone (Direct DRM, libdrm_sgpu, DMA-heap probe)"
+  }
 }
```

### `meta.json`: RADVXclipsePort.zip versus radv-xclipse940-eden-fixed.zip
```diff
--- RADVXclipsePort.zip
+++ radv-xclipse940-eden-fixed.zip
@@ -1,11 +1,11 @@
 {
   "schemaVersion": 1,
-  "name": "RADV Xclipse Port",
-  "description": "Radeon Vulkan driver port for Xclipse 940",
-  "author": "Alvaro",
-  "packageVersion": "01",
-  "vendor": "Mesa3D + Xclipse",
-  "driverVersion": "RADV Xclipse Port 0.1",
+  "name": "RADV Xclipse 940 SGPU",
+  "description": "Mesa RADV experimental build for Samsung Xclipse 940 SGPU",
+  "author": "RADV-Xclipse Project",
+  "packageVersion": "1",
+  "vendor": "Mesa",
+  "driverVersion": "Mesa 26.2.0-devel",
   "minApi": 34,
-  "libraryName": "libvulkan_radeon_work.so"
+  "libraryName": "libvulkan_radeon.so"
 }
```
