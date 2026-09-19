# 2026-09-19 — RADV audit, ICD load probe and 940 profile facts

Step 1 of the RADV → Quasar bridge: audit the seams, then test the cheapest
decisive question on hardware before writing integration code.

**Nothing here claims a Vulkan compute dispatch.** No shader ran through RADV.

## 1. Audit — where the seams are

Paths relative to `radv-xclipse/src/amd/vulkan/` unless noted. Verified by
reading the tree, not inferred.

```
RADV compute pipeline:
  radv_pipeline_compute.c:344  radv_CreateComputePipelines
  radv_pipeline_compute.c:265  radv_compute_pipeline_create
  radv_pipeline_compute.c:90   radv_compile_cs
  radv_pipeline_compute.c:78   radv_compute_pipeline_init

NIR final (and where the Quasar shadow hook sits):
  radv_pipeline_compute.c:90   radv_compile_cs, after radv_optimize_nir()
  radv_shader.c:3584           radv_shader_nir_to_asm
  radv_shader.c:3616           aco_compile_shader(...)  <- backend call
  radv_shader.c:3471           radv_aco_build_shader_binary  <- result callback

descriptor setup:
  radv_descriptor_set.c:700    radv_UpdateDescriptorSets
  radv_descriptor_set.c:495    radv_AllocateDescriptorSets
  radv_descriptors.h:47        radv_write_buffer_descriptor
  radv_descriptors.h:73        radv_write_buffer_descriptor_impl
  ../common/ac_descriptors.c:983  ac_build_raw_buffer_descriptor  <- the V#
  ../common/ac_descriptors.c:963  ac_build_buffer_descriptor

command dispatch:
  radv_cmd_buffer.c:9562       radv_CmdBindPipeline
  radv_cmd_buffer.c:8676       radv_CmdBindDescriptorSets2
  radv_cmd_buffer.c:15307      radv_CmdDispatchBase
  radv_cmd_buffer.c:15242      radv_compute_dispatch
  radv_cmd_buffer.c:15127      radv_upload_compute_shader_descriptors
  radv_cmd_buffer.c:14901      radv_emit_dispatch_packets

BO allocation:
  winsys/amdgpu/radv_amdgpu_bo.c:876   radv_amdgpu_winsys_bo_create
  winsys/amdgpu/radv_amdgpu_bo.c:1101  radv_amdgpu_winsys_bo_map
  winsys/amdgpu/radv_amdgpu_bo.c:208   radv_amdgpu_bo_va_op
  radv_device_memory.c:336             radv_AllocateMemory
  radv_buffer.c:120                    radv_CreateBuffer
  radv_buffer.c:140                    radv_BindBufferMemory2

queue submit:
  radv_queue.c:1984                    radv_queue_submit
  radv_queue.c:1756                    radv_queue_submit_normal
  winsys/amdgpu/radv_amdgpu_cs.c:1347  radv_amdgpu_winsys_cs_submit
  winsys/amdgpu/radv_amdgpu_cs.c:1097  radv_amdgpu_winsys_cs_submit_internal
  winsys/amdgpu/radv_amdgpu_cs.c:1851  radv_amdgpu_cs_submit

sync/wait:
  ../common/ac_linux_drm.c:489         ac_drm_cs_syncobj_export_sync_file
  ../common/ac_linux_drm.c:482         ac_drm_syncobj_wait_materialized
  (src/vulkan/runtime/vk_drm_syncobj.c, vk_fence.c, vk_semaphore.c)
```

Note on the last one: exporting a sync file from a syncobj whose fence has not
materialised **hard-locks this kernel**; the tree wraps every export in a 5 s
`DRM_SYNCOBJ_WAIT_FLAGS_WAIT_FOR_SUBMIT`. Quasar does not export syncobjs, so
it is not exposed today, but any Vulkan semaphore path will be.

## 2. Hardware gate — does a RADV ICD initialise on the 940?

Unrooted, so the Android loader cannot be used (the ICD would have to live in
`/vendor`). The probe `tools/radv-icd-probe.c` `dlopen`s the ICD directly and
drives `vk_icdGetInstanceProcAddr` by hand.

Against the prebuilt `packages/radv-xclipse940-eden-fixed/libvulkan_radeon.so`
(`run.log`):

```
icd_dlopen=PASS
icd_negotiate result=VK_SUCCESS version=5
instance_version=1.4.353
radv: info: Created an instance.
vkCreateInstance result=VK_SUCCESS
vkEnumeratePhysicalDevices result=VK_SUCCESS count=0
```

**The ICD loads and creates an instance, but enumerates zero physical
devices.** That prebuilt is Mesa 26.2.0-devel, i.e. *not* built from the
audited `radv-xclipse` tree (26.2.1), so it is evidence about that binary, not
about the tree.

Why it probably matters: the GPU is a **platform** device, not PCI.

```
/sys/class/drm/renderD128/device -> ../../../22200000.sgpu
subsystem -> /sys/bus/platform
DRIVER=sgpu   OF_COMPATIBLE_0=samsung-sgpu,samsung-sgpu
```

Stock RADV only accepts `DRM_BUS_PCI`. The audited tree adds
`supported_device |= device->bustype == DRM_BUS_PLATFORM;`
(`radv_physical_device.c:3242`), so the tree build is expected to get past
enumeration where this prebuilt does not. **Untested** — see the blocker.

## 3. 940 profile facts, measured (`profile.log`)

`tools/sgpu-profile-probe.c` reads these from the device instead of importing
them from the 920 reference.

| Fact | Value on SM-S926B |
| --- | --- |
| DRM driver | `amdgpu` **3.42.0**, date 20150101 |
| `device_id` | `0x73a0` |
| `chip_rev` / `external_rev` | `0x02600200` |
| `family` | 147 |
| CUs / SEs / SAs-per-SE | 12 / 1 / 2 |
| VA range | `0x8000000` .. `0x800000000000`, align 4096 |
| `gart_page_size` | 4096 |
| `ids_flags` | `0x4` |
| SoC (`ro.soc.model`) | `s5e9945` |
| Platform node | `22200000.sgpu` |

## 4. 920 reference vs 940 implementation — concrete divergences

These are the places where copying the 920 value would be wrong. Verified in
the tree, not assumed.

**a. The 920 tree classifies this device as UNKNOWN.**
`ac_gpu_info.c:195` defines `AC_MGFX_GEN(rev) = (rev >> 24) & 0xff` and
`AC_MGFX_MOD(rev) = (rev >> 16) & 0xff`. For `chip_rev = 0x02600200` that is
**gen 2, mod 0x60**. `ac_model_from_chip_rev` accepts only gen 0 / mod 0x60
(920) and gen 1 / mod 0x30 (530), so the 940 falls through to
`AC_XCLIPSE_UNKNOWN`. The SoC fallback does not rescue it either: the tree
knows `s5e9925` / `s5e9935` / `s5e8845`, and this device is `s5e9945`.

Consequence, and it is a lucky one: `gfx11_shader_core` is gated on
`xclipse_model != AC_XCLIPSE_NONE`, and `UNKNOWN` is not `NONE`, so with
`pci_id == 0x73a0` the GFX11 shader core and `desc_gfx_level = GFX11` **still
arm**. That matches what Quasar measured independently — GFX11 shader ISA,
GFX10_3 registers, GFX11-format descriptors. A real 940 entry should still be
added rather than relying on this.

**b. The memory guard's sysfs path is the 920's.**
`radv_amdgpu_bo.c:133` hardcodes
`/sys/devices/platform/16e00000.sgpu/mem_info_gtt_used`. The 940's node is
`22200000.sgpu`. On this device **both** paths read back `errno=2`, so the
guard would silently fall back to process-local accounting rather than
system-wide. The 8 GiB limit next to it is also a 920 platform number.
Status for the 940: **UNKNOWN**, must be measured.

**c. DRM version.** The tree's comments disagree with themselves — 3.40 in
`ac_linux_drm.c`, 3.42 in `radv_amdgpu_bo.c:1005`. Measured here: **3.42.0**.

**d. `has_vopd` / `no_delay_alu`** (`radv_shader.c:3565`) disable dual-issue
VALU and suppress `s_delay_alu` because the 920 core faults on them. Whether
the 940 shares that limitation is **UNKNOWN** and must be measured, not
inherited.

## 5. Blocker for the rest of this step

The integration needs an ICD built from the audited tree. That build
environment no longer exists on this machine:

* `quasar/deps-nir-20260907/` (meson, ninja, mako) — **gone**
* `glslangValidator.exe` — **absent anywhere on the machine**
* `build-jim-radv-reference.ps1` requires both, plus a glslang release
  matching a pinned SHA256

A previous session did complete this build (843/843 actions, 110 MB ICD,
`2026-09-19-radv-shadow-build-01`) but the artifact and its build tree are no
longer on disk. So every remaining item — routing `radv_compile_cs` into
Quasar, `VkBuffer` → Quasar BO/VA, descriptors, `vkCmdDispatch`,
`vkQueueSubmit` — is gated behind reconstructing that toolchain.

## Status separation

* **Proven on the SM-S926B:** the ICD loads and creates a Vulkan instance
  without root via `dlopen`; that prebuilt ICD enumerates **zero** devices;
  the GPU is a platform-bus device at `22200000.sgpu`; and every value in
  the profile table above.
* **Proven on the host only:** the audit map in section 1, and the source
  reading in section 4.
* **Not proven at all:** that a tree-built ICD enumerates the 940; any RADV
  compute pipeline, dispatch, submit or readback.
