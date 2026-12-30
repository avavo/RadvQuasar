#include "quasar_cache_policy.h"
#include "quasar_bc_layout.h"
#include "quasar_xclipse530_abi.h"
#include "quasar_device_contract.h"
#include "quasar_gpu_policy.h"
#include "quasar_memory_layout.h"
#include "quasar_memory_pressure.h"
#include "quasar_options.h"
#include "quasar_zpp_policy.h"
#include "quasar_vrs_policy.h"

#ifndef QUASAR_BC5_ASTC_DEFAULT
#define QUASAR_BC5_ASTC_DEFAULT 1
#endif

/*
 * Copyright © 2016 Red Hat.
 * Copyright © 2016 Bas Nieuwenhuizen
 *
 * based in part on anv driver which is:
 * Copyright © 2015 Intel Corporation
 *
 * SPDX-License-Identifier: MIT
 */

#include <errno.h>
#include <fcntl.h>
#include <stdarg.h>
#include <sys/stat.h>
#include <strings.h>
#include "quasar_diagnostics.h"
#include "radv_formats.h"
#include <unistd.h>
#include "util/os_file.h"
#include "util/os_misc.h"
#include "vulkan/vulkan_core.h"

#ifdef MAJOR_IN_SYSMACROS
#include <sys/sysmacros.h>
#endif

#include "vk_drm_syncobj.h"
#if DETECT_OS_ANDROID
#include "vk_android.h"
#endif
#include "vk_common_entrypoints.h"
#include "vk_log.h"
#include "vk_shader_module.h"

#include "tools/radv_debug.h"
#include "util/disk_cache.h"
#include "util/hex.h"
#include "util/u_debug.h"
#include "radv_android.h"
#include "radv_device.h"
#include "radv_entrypoints.h"
#include "radv_instance.h"
#include "radv_physical_device.h"
#include <pthread.h>
#include "radv_pipeline_rt.h"
#include "radv_video.h"
#include "radv_wsi.h"

#ifdef _WIN32
typedef void *drmDevicePtr;
#else
#include "drm-uapi/amdgpu_drm.h"
#include "util/os_drm.h"
#include "winsys/amdgpu/radv_amdgpu_winsys_public.h"
#endif
#include "git_sha1.h"

#if RADV_LLVM_BACKEND
#include <llvm-c/Target.h>

#endif


#ifdef _WIN32
#define RADV_SUPPORT_CALIBRATED_TIMESTAMPS 0
#else
#define RADV_SUPPORT_CALIBRATED_TIMESTAMPS 1
#endif

/* Xclipse 940 under the Winlator-family Vulkan Wrapper (libvulkan_wrapper.so, the ICD that loads
 * this driver through adrenotools): the Wrapper and the BCn layer shipped with it
 * (VK_LAYER_BCN_BCnLayer) choose BCn emulation by driverID alone. Only
 * VK_DRIVER_ID_SAMSUNG_PROPRIETARY keeps BC1-BC3 native; for any other driver both emulate them,
 * and both emulations break DXVK 2.x uploads (the layer misses vkCmdCopyBufferToImage2 in the
 * builds launchers ship, the Wrapper's CPU path fails copy2/padded/mip uploads): Cuphead drew raw
 * BC3 blocks as RGBA8. This texture unit decodes BC1-BC3 exactly like the vendor driver
 * (bit-identical readback on SM-S926B), so under the Wrapper report the Samsung ID and get the
 * vendor driver's treatment; BC4-BC7 stay emulated as for the vendor driver. Elsewhere the RADV
 * ID is kept. RADV_XCLIPSE_DRIVER_ID / debug.radv_xclipse_driver_id = "radv" or "samsung" forces
 * either, and "auto" picks by the Wrapper as above.
 *
 * The RE9 builds use 1: vkd3d-proton treats the Samsung ID as a tiler (render-pass barriers, a full GPU
 * barrier per ExecuteCommandLists) and the RE9 container emulates no BCn in the Wrapper. Set
 * RADV_XCLIPSE_DRIVER_ID=samsung (or auto) for apps whose Wrapper/BCn layer needs the Samsung ID. */
static VkDriverId
radv_xclipse_driver_id(const struct radv_physical_device *pdev)
{
   if (pdev->info.xclipse_model != AC_XCLIPSE_940)
      return VK_DRIVER_ID_MESA_RADV;

   const char *e = getenv("RADV_XCLIPSE_DRIVER_ID");
   char val[92] = {0};
   if (e && e[0])
      snprintf(val, sizeof(val), "%s", e);
#if DETECT_OS_ANDROID
   else
      quasar_read_property("debug.radv_xclipse_driver_id", val, sizeof(val));
#endif
   if (!val[0])
      snprintf(val, sizeof(val), "%s",
               quasar_ram_enabled() ? "radv" : "auto");

   bool samsung;
   const char *why;
   if (!strcmp(val, "radv")) {
      samsung = false;
      why = e && e[0] ? "forced" : "build default";
   } else if (!strcmp(val, "samsung")) {
      samsung = true;
      why = e && e[0] ? "forced" : "build default";
   } else {
      samsung = quasar_module_loaded("libvulkan_wrapper.so");
      why = samsung ? "Wrapper loaded" : "no Wrapper";
   }

   fprintf(stderr, "radv: Xclipse 940 driverID=%s (%s, RADV_XCLIPSE_DRIVER_ID)\n", samsung ? "samsung" : "radv",
           why);
   return samsung ? VK_DRIVER_ID_SAMSUNG_PROPRIETARY : VK_DRIVER_ID_MESA_RADV;
}

/* The Winlator Wrapper emulates BC4-BC7 for this driver whenever WRAPPER_EMULATE_BCN > 0 (unset
 * means 3) and says so in the legacy vkGetPhysicalDeviceFormatProperties (SAMPLED | BLIT_SRC |
 * FILTER_LINEAR | TRANSFER_DST) and in the image-format queries, but passes
 * vkGetPhysicalDeviceFormatProperties2 through, so VkFormatProperties3 is 0 (measured on SM-S926B,
 * Winlator vanilla). DXVK 2.x reads only VkFormatProperties3: it creates the BC7 texture, then
 * refuses its SRV (RE2 DX11: "createShaderResourceView failed", E_INVALIDARG, format 98 =
 * BC7_UNORM). Under the Wrapper, report that same legacy answer in Properties2/3 for BC4-BC7.
 * BC1-BC3 keep their native features, and nothing changes without the Wrapper, with
 * RADV_XCLIPSE_BC_EMULATION, or with WRAPPER_EMULATE_BCN=0 (its legacy query still claims BC4-BC7
 * there, but nothing asked it to emulate them). RADV_XCLIPSE_WRAPPER_BC_FEATURES=0 /
 * debug.radv_xclipse_wrapper_bc_features=0 turns it off. */
static bool
radv_xclipse_wrapper_bc_features(const struct radv_physical_device *pdev)
{
   if (pdev->info.xclipse_model != AC_XCLIPSE_940 || pdev->emulate_bc)
      return false;

   if (!quasar_module_loaded("libvulkan_wrapper.so"))
      return false;

   const char *e = getenv("RADV_XCLIPSE_WRAPPER_BC_FEATURES");
   char val[92] = {0};
   if (e && e[0])
      snprintf(val, sizeof(val), "%s", e);
   else
      quasar_read_property("debug.radv_xclipse_wrapper_bc_features", val, sizeof(val));
   const bool enabled = !val[0] || atoi(val) != 0;

   const char *w = getenv("WRAPPER_EMULATE_BCN");
   const int wrapper_bcn = w ? atoi(w) : 3;
   const bool on = enabled && wrapper_bcn > 0;

   fprintf(stderr, "radv: Xclipse 940 BC4-BC7 FormatProperties2 = Wrapper legacy answer: %s (WRAPPER_EMULATE_BCN=%d, "
                   "RADV_XCLIPSE_WRAPPER_BC_FEATURES)\n", on ? "on" : "off", wrapper_bcn);
   return on;
}

static bool
radv_perf_query_supported(const struct radv_physical_device *pdev)
{
   const struct radv_instance *instance = radv_physical_device_instance(pdev);

   /* SQTT / SPM interfere with the register states for perf counters. */
   return pdev->info.gfx_level >= GFX10_3 && pdev->info.gfx_level <= GFX12 &&
          !(instance->vk.trace_mode & RADV_TRACE_MODE_RGP);
}

static bool
radv_taskmesh_enabled(const struct radv_physical_device *pdev)
{
   const struct radv_instance *instance = radv_physical_device_instance(pdev);

   if (RADV_DEBUG(instance, NO_MESH_SHADER))
      return false;

   return pdev->use_ngg && !pdev->use_llvm && pdev->info.gfx_level >= GFX10_3 && radv_compute_queue_enabled(pdev) &&
          (!pdev->info.has_taskmesh_indirect0_bug || quasar_soc_is_supported_xclipse(pdev->info.xclipse_model)) &&
          (pdev->info.xclipse_model != AC_XCLIPSE_940 ||
           debug_get_bool_option("RADV_XCLIPSE_TASKMESH", true));
}

static bool
radv_task_shader_enabled(const struct radv_physical_device *pdev)
{
   return radv_taskmesh_enabled(pdev);
}

bool
radv_spm_trace_enabled(const struct radv_physical_device *pdev)
{
   const struct radv_instance *instance = radv_physical_device_instance(pdev);

   return (instance->vk.trace_mode & RADV_TRACE_MODE_RGP) &&
          debug_get_bool_option("RADV_THREAD_TRACE_CACHE_COUNTERS", pdev->info.gfx_level >= GFX10);
}

bool
radv_tmz_enabled(const struct radv_physical_device *pdev)
{
   const struct radv_instance *instance = radv_physical_device_instance(pdev);

   /* TODO: Fix GFX/SDMA rings hang on GFX9 APUs. */
   const bool radv_supports_tmz = pdev->info.gfx_level >= GFX10 || pdev->info.family == CHIP_VEGA10;

   /* Samsung protects GPU allocations through a secure DMA heap, not generic
    * AMDGPU_GEM_CREATE_ENCRYPTED allocation. Generic TMZ rebooted this device. */
   if (pdev->info.xclipse_model == AC_XCLIPSE_940)
      return pdev->xclipse_secure_heap && !(RADV_DEBUG(instance, NO_TMZ));

   return pdev->info.has_tmz_support && radv_supports_tmz && !(RADV_DEBUG(instance, NO_TMZ));
}

bool
radv_sparse_enabled(const struct radv_physical_device *pdev)
{
   const struct radv_instance *instance = radv_physical_device_instance(pdev);

   if (instance->queue_disable_flags & RADV_QUEUE_DISABLE_SPARSE)
      return false;

   /* Vulkan requires at least 2 GiB of sparse address space. */
   if (pdev->info.sparse_va_size < (1ull << 31))
      return false;

   return pdev->info.has_sparse || (instance->experimental_flags & RADV_EXPERIMENTAL_SPARSE);
}

bool
radv_transfer_queue_enabled(const struct radv_physical_device *pdev)
{
   const struct radv_instance *instance = radv_physical_device_instance(pdev);

   /* Check if the GPU has SDMA support and transfer queues are allowed. The queue
    * is exposed when the experimental flag is set or when a per-application drirc
    * profile opts in (radv_enable_transfer_queue). */
   if (pdev->info.sdma_ip_version == SDMA_UNKNOWN || !pdev->info.ip[AMD_IP_SDMA].num_queues ||
       (!(instance->experimental_flags & RADV_EXPERIMENTAL_TRANSFER_QUEUE) &&
        !pdev->drirc.performance.enable_transfer_queue))
      return false;

   if (!radv_compute_queue_enabled(pdev))
      return false;

   return pdev->info.gfx_level >= GFX7 && !(instance->queue_disable_flags & RADV_QUEUE_DISABLE_TRANSFER);
}

static bool
radv_video_decode_queue_enabled(const struct radv_physical_device *pdev)
{
   const struct radv_instance *instance = radv_physical_device_instance(pdev);

   return pdev->video_decode_enabled && pdev->info.ip[pdev->vid_decode_ip].num_queues > 0 &&
          !(instance->queue_disable_flags & RADV_QUEUE_DISABLE_VIDEO_DEC);
}

static bool
radv_video_encode_queue_enabled(const struct radv_physical_device *pdev)
{
   const struct radv_instance *instance = radv_physical_device_instance(pdev);

   return pdev->video_encode_enabled && pdev->info.ip[AMD_IP_VCN_ENC].num_queues > 0 &&
          !(instance->queue_disable_flags & RADV_QUEUE_DISABLE_VIDEO_ENC);
}

bool
radv_compute_queue_enabled(const struct radv_physical_device *pdev)
{
   const struct radv_instance *instance = radv_physical_device_instance(pdev);

   return pdev->info.ip[AMD_IP_COMPUTE].num_queues > 0 &&
          (!(instance->queue_disable_flags & RADV_QUEUE_DISABLE_COMPUTE) || !pdev->info.has_graphics);
}

bool
radv_graphics_queue_enabled(const struct radv_physical_device *pdev)
{
   const struct radv_instance *instance = radv_physical_device_instance(pdev);

   return pdev->info.ip[AMD_IP_GFX].num_queues > 0 && !(instance->queue_disable_flags & RADV_QUEUE_DISABLE_GENERAL);
}

bool
radv_emulated_graphics_queue_enabled(const struct radv_physical_device *pdev)
{
   /* Xclipse task emulation shares a device ring. Do not expose a second
    * graphics queue that could use the ring concurrently. */
   return radv_graphics_queue_enabled(pdev) && !pdev->xclipse_taskmesh_emul &&
          pdev->drirc.misc.emulate_second_gfx_queue;
}

static bool
radv_vrs_attachment_enabled(const struct radv_physical_device *pdev)
{
   return pdev->info.gfx_level >= GFX11 || pdev->use_hiz;
}

static bool
radv_calibrated_timestamps_enabled(const struct radv_physical_device *pdev)
{
   return RADV_SUPPORT_CALIBRATED_TIMESTAMPS && !(pdev->info.family == CHIP_RAVEN || pdev->info.family == CHIP_RAVEN2);
}

static bool
radv_filter_minmax_enabled(const struct radv_physical_device *pdev)
{
   /* Tahiti and Verde only: reduction mode is unsupported due to a bug
    * (it might work sometimes, but that's not enough)
    */
   return !(pdev->info.family == CHIP_TAHITI || pdev->info.family == CHIP_VERDE);
}

uint64_t
radv_max_bo_size(const struct radv_physical_device *pdev)
{
   if (pdev->info.xclipse_model == AC_XCLIPSE_940 &&
       quasar_cached_integer("RADV_XCLIPSE_ALLOC_2GB", "debug.radv_xclipse_alloc_2gb", 10, 0) == 1)
      return UINT64_C(2) << 30;

   return RADV_MAX_MEMORY_ALLOCATION_SIZE;
}

static bool
radv_cooperative_matrix_enabled(const struct radv_physical_device *pdev)
{
   if (pdev->info.xclipse_model == AC_XCLIPSE_940)
      return !pdev->use_llvm &&
             quasar_cached_integer("RADV_XCLIPSE_COOPMAT", "debug.radv_xclipse_coopmat", 10, 0) == 1;

   return pdev->info.gfx_level >= GFX11 && !pdev->use_llvm;
}

static bool
radv_cooperative_matrix2_nv_enabled(const struct radv_physical_device *pdev)
{
   if (!radv_cooperative_matrix_enabled(pdev))
      return false;

   return pdev->drirc.features.cooperative_matrix2_nv;
}

static bool
radv_bfloat16_enabled(const struct radv_physical_device *pdev)
{
   const struct radv_instance *instance = radv_physical_device_instance(pdev);

   if (pdev->info.gfx_level < GFX11)
      return false;

   /* GFX11-11.5 has precision issues. */
   return (instance->experimental_flags & RADV_EXPERIMENTAL_BFLOAT16) || pdev->info.gfx_level >= GFX12;
}

static bool
radv_shader_fp16_enabled(const struct radv_physical_device *pdev)
{
   /* GFX8 supports fp16, but not double rate packed math.  We don't enable
    * that by default because it can sometimes hurt perf.
    */
   return pdev->info.compiler_info.has_packed_math_16bit ||
          (pdev->info.gfx_level == GFX8 && pdev->drirc.features.enable_float16_gfx8);
}

bool
radv_host_image_copy_enabled(const struct radv_physical_device *pdev)
{
   const struct radv_instance *instance = radv_physical_device_instance(pdev);
   /* TODO: HIC is supported on GFX9 but it's still experimental there. */
   return pdev->info.gfx_level >= GFX10 ||
          (pdev->info.gfx_level == GFX9 && (instance->experimental_flags & RADV_EXPERIMENTAL_HIC));
}

static bool
radv_split_barrier_enabled(const struct radv_physical_device *pdev)
{
   return pdev->info.gfx_level >= GFX12 && !pdev->use_llvm;
}

static bool
radv_compression_control_enabled(const struct radv_physical_device *pdev)
{
   /* Not useful on GFX12. */
   return pdev->info.gfx_level < GFX12;
}

static bool
radv_shader_abort_enabled(const struct radv_physical_device *pdev)
{
   const struct radv_instance *instance = radv_physical_device_instance(pdev);

   return !pdev->use_llvm && !(instance->experimental_flags & RADV_EXPERIMENTAL_ELF);
}

bool
radv_is_rt_wave64_enabled(const struct radv_physical_device *pdev)
{
   const struct radv_instance *instance = radv_physical_device_instance(pdev);

   return instance->perftest_flags & RADV_PERFTEST_RT_WAVE_64 || pdev->drirc.debug.rt_wave64;
}

bool
radv_enable_rt(const struct radv_physical_device *pdev)
{
   if (!pdev->info.compiler_info.has_image_bvh_intersect_ray && !radv_emulate_rt(pdev))
      return false;

   if (pdev->use_llvm)
      return false;

   return true;
}

bool
radv_emulate_rt(const struct radv_physical_device *pdev)
{
   const struct radv_instance *instance = radv_physical_device_instance(pdev);
   if (instance->experimental_flags & RADV_EXPERIMENTAL_EMULATE_RT)
      return true;

   /* Do not force emulated RT on GPUs that have native support. */
   return !pdev->info.compiler_info.has_image_bvh_intersect_ray && pdev->drirc.features.emulate_rt;
}

bool
radv_use_bvh8(const struct radv_physical_device *pdev)
{
   const struct radv_instance *instance = radv_physical_device_instance(pdev);
   return pdev->info.gfx_level >= GFX12 && !radv_emulate_rt(pdev) && !(RADV_DEBUG(instance, BVH4));
}

bool
radv_is_dcc_disabled(const struct radv_physical_device *pdev)
{
   const struct radv_instance *instance = radv_physical_device_instance(pdev);

   return RADV_DEBUG(instance, NO_DCC) || pdev->drirc.debug.disable_dcc;
}

static bool
radv_device_coherent_memory_enabled(const struct radv_physical_device *pdev)
{
   return pdev->info.has_l2_uncached &&
          (!pdev->info.has_out_of_order_uncached_l2 || pdev->drirc.features.device_coherent_memory);
}

static void
parse_hex(char *out, const char *in, unsigned length)
{
   for (unsigned i = 0; i < length; ++i)
      out[i] = 0;

   for (unsigned i = 0; i < 2 * length; ++i) {
      unsigned v = in[i] <= '9' ? in[i] - '0' : (in[i] >= 'a' ? (in[i] - 'a' + 10) : (in[i] - 'A' + 10));
      out[i / 2] |= v << (4 * (1 - i % 2));
   }
}

static void
quasar_uuid_options(void *context, const void *bytes, size_t size)
{
   _mesa_blake3_update(context, bytes, size);
}

int radv_xclipse_color32_mode(void);

static int
radv_device_get_cache_uuid(struct radv_physical_device *pdev, void *uuid)
{
   blake3_hasher ctx;
   unsigned char blake3[BLAKE3_KEY_LEN];

   memset(uuid, 0, VK_UUID_SIZE);
   _mesa_blake3_init(&ctx);

#ifdef RADV_BUILD_ID_OVERRIDE
   {
      unsigned size = strlen(RADV_BUILD_ID_OVERRIDE) / 2;
      char *data = alloca(size);
      parse_hex(data, RADV_BUILD_ID_OVERRIDE, size);
      _mesa_blake3_update(&ctx, data, size);
   }
#else
   if (!disk_cache_get_function_identifier(radv_device_get_cache_uuid, &ctx))
      return -1;
#endif

   if (!quasar_cache_platform_fingerprint(quasar_soc_is_supported_xclipse(pdev->info.xclipse_model),
                                         quasar_uuid_options, &ctx))
      return -1;

   static const char format_abi[] = "quasar-bc7-astc-only-v4-readback";
   const uint32_t astc_only = pdev->xclipse_bc7_astc_only;
   _mesa_blake3_update(&ctx, &astc_only, sizeof(astc_only));
   const uint32_t astc_block = pdev->xclipse_bc7_astc_block;
   _mesa_blake3_update(&ctx, &astc_block, sizeof(astc_block));
   const uint32_t readback_astc8 = quasar_cached_integer("QUASAR_BC7_READBACK_ASTC8", "debug.quasar_bc7_readback_astc8", 10, 0) != 0;
   _mesa_blake3_update(&ctx, &readback_astc8, sizeof(readback_astc8));
   _mesa_blake3_update(&ctx, format_abi, sizeof(format_abi));
   if (pdev->info.xclipse_model == AC_XCLIPSE_530) {
      static const char titan_abi[] = QUASAR_XCLIPSE530_ABI;
      _mesa_blake3_update(&ctx, titan_abi, sizeof(titan_abi));
   }
   /* Include the Quasar driver revision even when the build ID is overridden. */
   static const char quasar_driver_abi[] = "quasar-v049x-xclipse-920-530-v1";
   _mesa_blake3_update(&ctx, quasar_driver_abi, sizeof(quasar_driver_abi));
   /* The Xclipse SoCs share PCI ID 0x73a0. Keep pipeline caches isolated even
    * when their compiler and format options happen to match. */
   if (quasar_soc_is_supported_xclipse(pdev->info.xclipse_model))
      _mesa_blake3_update(&ctx, &pdev->info.xclipse_model, sizeof(pdev->info.xclipse_model));
   /* Xclipse exposes GFX11 shader export conventions behind a GFX10.3 command processor. The
    * fragment-export encoding changed from GFX10.3's paired channel mask + COMPR to GFX11's
    * per-VGPR channel mask without COMPR. Keep binaries compiled with the old encoding out of
    * the cache on these hybrid devices. */
   if (pdev->info.gfx11_shader_core && pdev->info.gfx_level < GFX11) {
      static const char hybrid_ps_export_abi[] = "quasar-xclipse-hybrid-gfx11-ps-export-v3";
      _mesa_blake3_update(&ctx, hybrid_ps_export_abi, sizeof(hybrid_ps_export_abi));
   }
   if (pdev->info.xclipse_model == AC_XCLIPSE_540) {
      /* Separate legacy streamout pipelines from the modern geometry path,
       * including when the 540 comparison switch is changed. */
      static const char geometry_abi[] = "quasar-xclipse540-modern-ge-v1";
      const uint32_t modern_geometry = pdev->gfx11_ge;
      _mesa_blake3_update(&ctx, geometry_abi, sizeof(geometry_abi));
      _mesa_blake3_update(&ctx, &modern_geometry, sizeof(modern_geometry));
      static const char exp_vm_abi[] = "quasar-xclipse540-exp-vm-v1";
      const uint32_t exp_valid_mask =
         quasar_cached_integer("RADV_XCLIPSE_EXP_VM", "debug.radv_xclipse_exp_vm", 10, 1) != 0;
      _mesa_blake3_update(&ctx, exp_vm_abi, sizeof(exp_vm_abi));
      _mesa_blake3_update(&ctx, &exp_valid_mask, sizeof(exp_valid_mask));
      static const char bcn_carrier_abi[] = "quasar-xclipse540-bc4-r8-bc7-rgba-v1";
      const uint32_t exact_bc4_mode1 =
         quasar_cached_integer("QUASAR_BCN_COMPRESSED", "debug.quasar_bcn_compressed", 10,
                               quasar_ram_enabled() ? 2 : 1) == 1;
      _mesa_blake3_update(&ctx, bcn_carrier_abi, sizeof(bcn_carrier_abi));
      _mesa_blake3_update(&ctx, &exact_bc4_mode1, sizeof(exact_bc4_mode1));
      /* BC formats were not advertised by the previous 540 package. Keep those
       * pipeline binaries separate now that BC image emulation is enabled by
       * default on Ariel. */
      static const char bcn_emulation_abi[] = "quasar-xclipse540-bcn-decode-v1";
      const uint32_t bc_emulation = pdev->emulate_bc;
      _mesa_blake3_update(&ctx, bcn_emulation_abi, sizeof(bcn_emulation_abi));
      _mesa_blake3_update(&ctx, &bc_emulation, sizeof(bc_emulation));
   }
   if (pdev->info.xclipse_model == AC_XCLIPSE_920 || pdev->info.xclipse_model == AC_XCLIPSE_530) {
      static const char experimental_abi[] = "quasar-xclipse920-530-review-v2";
      const uint32_t delay_alu = quasar_option_integer("RADV_XCLIPSE_DELAY_ALU",
         "debug.radv_xclipse_delay_alu", 10, pdev->info.xclipse_model != AC_XCLIPSE_920, NULL) != 0;
      const uint32_t soft_fp64 = quasar_soft_fp64_enabled();
      const uint32_t bc_emulation = pdev->emulate_bc;
      const uint32_t modern_geometry = pdev->gfx11_ge;
      _mesa_blake3_update(&ctx, experimental_abi, sizeof(experimental_abi));
      if (pdev->info.xclipse_model == AC_XCLIPSE_920) {
         static const char voyager_abi[] = "quasar-xclipse920-review-v3";
         _mesa_blake3_update(&ctx, voyager_abi, sizeof(voyager_abi));
      } else {
         static const char titan_abi[] = "quasar-xclipse530-wave64-ab-v2";
         _mesa_blake3_update(&ctx, titan_abi, sizeof(titan_abi));
      }
      _mesa_blake3_update(&ctx, &delay_alu, sizeof(delay_alu));
      _mesa_blake3_update(&ctx, &soft_fp64, sizeof(soft_fp64));
      _mesa_blake3_update(&ctx, &bc_emulation, sizeof(bc_emulation));
      _mesa_blake3_update(&ctx, &modern_geometry, sizeof(modern_geometry));
      if (pdev->info.xclipse_model == AC_XCLIPSE_530) {
         const uint32_t bcn_exact = quasar_cached_integer("QUASAR_530_BCN_EXACT", "debug.quasar_530_bcn_exact", 10, 1) != 0;
         _mesa_blake3_update(&ctx, &bcn_exact, sizeof(bcn_exact));
         const uint32_t bc7_astc = pdev->xclipse_native_astc;
         _mesa_blake3_update(&ctx, &bc7_astc, sizeof(bc7_astc));
      }
   }
   const uint32_t partial_unroll = pdev->info.xclipse_model == AC_XCLIPSE_940
      ? quasar_cached_u32("QUASAR_PARTIAL_UNROLL", 10, 8) : 0;
   _mesa_blake3_update(&ctx, &partial_unroll, sizeof(partial_unroll));
   const int unroll_cost = quasar_cached_integer("RADV_XCLIPSE_UNROLL", "debug.radv_xclipse_unroll", 10, -1);
   _mesa_blake3_update(&ctx, &unroll_cost, sizeof(unroll_cost));
   const uint32_t wave64_fallback = (pdev->info.xclipse_model == AC_XCLIPSE_940 ||
                                    pdev->info.xclipse_model == AC_XCLIPSE_530) &&
      quasar_cached_integer("QUASAR_WAVE64_FALLBACK", "debug.quasar_wave64_fallback", 10, 1);
   _mesa_blake3_update(&ctx, &wave64_fallback, sizeof(wave64_fallback));
   const uint32_t bcn_compressed = quasar_cached_integer("QUASAR_BCN_COMPRESSED", "debug.quasar_bcn_compressed", 10, quasar_ram_enabled() ? 2 : 1);
   _mesa_blake3_update(&ctx, &bcn_compressed, sizeof(bcn_compressed));
   if (pdev->info.xclipse_model == AC_XCLIPSE_940) {
      const uint32_t bcn_exact_940 =
         quasar_cached_integer("QUASAR_940_BCN_EXACT", "debug.quasar_940_bcn_exact", 10, 0) != 0;
      _mesa_blake3_update(&ctx, &bcn_exact_940, sizeof(bcn_exact_940));
   }
   const uint32_t bcn_carriers[3] = {
      pdev->xclipse_bc_astc,
      pdev->xclipse_bc6h_rgb9e5,
      quasar_cached_integer("QUASAR_BC7_BC3", "debug.quasar_bc7_bc3", 10,
                            pdev->info.xclipse_model != AC_XCLIPSE_540 &&
                            pdev->info.xclipse_model != AC_XCLIPSE_530 &&
                            pdev->info.xclipse_model != AC_XCLIPSE_920) != 0,
   };
   _mesa_blake3_update(&ctx, bcn_carriers, sizeof(bcn_carriers));
   /* Split sampling changes the descriptor layout and shader lowering. */
   static const char bc6h_abi[] = "quasar-bc6h-split-v2";
   const uint32_t bc6h_policy[] = {
      quasar_cached_integer("QUASAR_BC6H_SPLIT", "debug.quasar_bc6h_split", 10, 1) != 0,
      quasar_cached_integer("QUASAR_BC6H_DUAL_SPLIT", "debug.quasar_bc6h_dual_split", 10, 1) != 0,
      quasar_cached_integer("QUASAR_BC4_BC3", "debug.quasar_bc4_bc3", 10, 1) != 0,
      quasar_cached_integer("QUASAR_BC7_ASTC4", "debug.quasar_bc7_astc4", 10, 1) != 0,
   };
   _mesa_blake3_update(&ctx, bc6h_abi, sizeof(bc6h_abi));
   _mesa_blake3_update(&ctx, bc6h_policy, sizeof(bc6h_policy));
   /* An unset BC7_BC3 selects ASTC, while an explicit 1 selects BC3.
    * Include the option's three states and the effective ASTC policy.
    */
   static const char astc4_abi[] = "quasar-bcn-astc4-default-v2";
   const uint32_t astc4_policy[] = {
      (uint32_t)quasar_cached_integer("QUASAR_BC7_BC3", "debug.quasar_bc7_bc3", 10, -1),
      (uint32_t)quasar_cached_integer("QUASAR_530_BCN_EXACT", "debug.quasar_530_bcn_exact", 10, -1),
      pdev->xclipse_bc_astc, pdev->xclipse_bc5_astc_3d,
      pdev->xclipse_native_astc, pdev->info.xclipse_astc_4x4,
      quasar_bcn_memory_profile_explicit(),
   };
   _mesa_blake3_update(&ctx, astc4_abi, sizeof(astc4_abi));
   _mesa_blake3_update(&ctx, astc4_policy, sizeof(astc4_policy));
   if (pdev->info.xclipse_model == AC_XCLIPSE_940) {
      /* Hash the effective storage policy. Raw options can be unset, and the
       * BC5 default differs from the old cache-key fallback. Layout and
       * shader caches must not collide across carrier or alias choices. */
      static const char storage_abi[] = "quasar-940-bcn-storage-key-v2";
      const uint32_t storage[] = {
         pdev->xclipse_bc5_astc_3d, pdev->xclipse_bc5_alias, pdev->xclipse_bc5_astc_alias, pdev->xclipse_bc7_alias,
         pdev->xclipse_bc7_astc8, pdev->xclipse_native_astc, pdev->info.xclipse_astc_ldr,
      };
      _mesa_blake3_update(&ctx, storage_abi, sizeof(storage_abi));
      _mesa_blake3_update(&ctx, storage, sizeof(storage));
   }
   if (pdev->info.xclipse_model == AC_XCLIPSE_940 &&
       quasar_cached_integer("QUASAR_BC7_ASTC_8X8", "debug.quasar_bc7_astc_8x8", 10, 0) != 0) {
      static const char astc8_abi[] = "quasar-bc7-astc8-v1";
      _mesa_blake3_update(&ctx, astc8_abi, sizeof(astc8_abi));
   }
   if (pdev->info.xclipse_model == AC_XCLIPSE_940) {
      static const char bc7_policy_abi[] = "quasar-049h-ram-v1";
      const uint32_t ram_preset = quasar_ram_enabled();
      const uint32_t xclipse_rgb_backing = pdev->xclipse_rgb8;
      const uint32_t soft_fp64 = quasar_soft_fp64_enabled();
      const uint32_t device_load_dlc = quasar_device_load_dlc_enabled();
      const uint32_t delay_alu =
         quasar_cached_integer("RADV_XCLIPSE_DELAY_ALU", "debug.radv_xclipse_delay_alu", 10, 1) != 0;
      const uint32_t exp_valid_mask =
         quasar_cached_integer("RADV_XCLIPSE_EXP_VM", "debug.radv_xclipse_exp_vm", 10, 1) != 0;
      const int32_t color32_mode = radv_xclipse_color32_mode();
      const uint32_t xclipse_sampling =
         quasar_soc_is_supported_xclipse(pdev->info.xclipse_model) &&
         pdev->info.compiler_info.descriptors.generation == GFX11 && quasar_xclipse_sampling_enabled();
      _mesa_blake3_update(&ctx, &ram_preset, sizeof(ram_preset));
      _mesa_blake3_update(&ctx, &xclipse_rgb_backing, sizeof(xclipse_rgb_backing));
      _mesa_blake3_update(&ctx, bc7_policy_abi, sizeof(bc7_policy_abi));
      _mesa_blake3_update(&ctx, &soft_fp64, sizeof(soft_fp64));
      _mesa_blake3_update(&ctx, &device_load_dlc, sizeof(device_load_dlc));
      _mesa_blake3_update(&ctx, &pdev->xclipse_texture_features, sizeof(pdev->xclipse_texture_features));
      _mesa_blake3_update(&ctx, &delay_alu, sizeof(delay_alu));
      _mesa_blake3_update(&ctx, &exp_valid_mask, sizeof(exp_valid_mask));
      _mesa_blake3_update(&ctx, &color32_mode, sizeof(color32_mode));
      _mesa_blake3_update(&ctx, &xclipse_sampling, sizeof(xclipse_sampling));
   }

#if RADV_LLVM_BACKEND
   if (pdev->use_llvm && !disk_cache_get_function_identifier(LLVMInitializeAMDGPUTargetInfo, &ctx))
      return -1;
#endif

   _mesa_blake3_final(&ctx, blake3);

   memcpy(uuid, blake3, VK_UUID_SIZE);
   return 0;
}

static void
radv_get_driver_uuid(void *uuid)
{
   ac_compute_driver_uuid(uuid, VK_UUID_SIZE);
}

static void
radv_get_device_uuid(const struct radeon_info *gpu_info, void *uuid)
{
   ac_compute_device_uuid(gpu_info, uuid, VK_UUID_SIZE);
}

static void
radv_get_optimal_tiling_layout_uuid(struct radv_physical_device *pdev, void *uuid)
{
   unsigned char blake3[BLAKE3_KEY_LEN];
   uint8_t cache_uuid[VK_UUID_SIZE];
   blake3_hasher ctx;

   radv_device_get_cache_uuid(pdev, cache_uuid);

   /* The block memcpy optimization in addrlib is chip-specific. */
   _mesa_blake3_init(&ctx);
   _mesa_blake3_update(&ctx, cache_uuid, sizeof(cache_uuid));
   _mesa_blake3_update(&ctx, &pdev->info.family, sizeof(pdev->info.family));
   _mesa_blake3_final(&ctx, blake3);

   memcpy(uuid, blake3, VK_UUID_SIZE);
}

static bool
radv_xclipse_single_queue_family(const struct radv_physical_device *pdev)
{
   return pdev->info.xclipse_model == AC_XCLIPSE_940 && radv_graphics_queue_enabled(pdev) &&
          debug_get_bool_option("RADV_XCLIPSE_SINGLE_QUEUE_FAMILY", true);
}

static void
radv_physical_device_init_queue_table(struct radv_physical_device *pdev)
{
   int idx = 0;

   for (unsigned i = 0; i < RADV_MAX_QUEUE_FAMILIES; i++)
      pdev->vk_queue_to_radv[i] = RADV_MAX_QUEUE_FAMILIES + 1;

   if (radv_xclipse_single_queue_family(pdev)) {
      pdev->vk_queue_to_radv[0] = RADV_QUEUE_GENERAL;
      pdev->num_queues = 1;
      return;
   }

   if (radv_graphics_queue_enabled(pdev)) {
      pdev->vk_queue_to_radv[idx] = RADV_QUEUE_GENERAL;
      idx++;
   }

   if (radv_compute_queue_enabled(pdev)) {
      pdev->vk_queue_to_radv[idx] = RADV_QUEUE_COMPUTE;
      idx++;
   }

   if (radv_video_decode_queue_enabled(pdev)) {
      pdev->vk_queue_to_radv[idx] = RADV_QUEUE_VIDEO_DEC;
      idx++;
   }

   if (radv_transfer_queue_enabled(pdev)) {
      pdev->vk_queue_to_radv[idx] = RADV_QUEUE_TRANSFER;
      idx++;
   }

   if (radv_video_encode_queue_enabled(pdev)) {
      pdev->vk_queue_to_radv[idx] = RADV_QUEUE_VIDEO_ENC;
      idx++;
   }

   if (radv_dedicated_sparse_queue_enabled(pdev)) {
      pdev->vk_queue_to_radv[idx] = RADV_QUEUE_SPARSE;
      idx++;
   }

   pdev->num_queues = idx;
}

enum radv_heap {
   RADV_HEAP_VRAM = 1 << 0,
   RADV_HEAP_GTT = 1 << 1,
   RADV_HEAP_VRAM_VIS = 1 << 2,
   RADV_HEAP_MAX = 1 << 3,
};

static uint64_t
radv_get_adjusted_vram_size(struct radv_physical_device *pdev)
{
   int ov = pdev->drirc.misc.override_vram_size;
   if (ov >= 0)
      return MIN2((uint64_t)pdev->info.vram_size_kb * 1024, (uint64_t)ov << 20);
   return (uint64_t)pdev->info.vram_size_kb * 1024;
}

static uint64_t
radv_get_visible_vram_size(struct radv_physical_device *pdev)
{
   return MIN2(radv_get_adjusted_vram_size(pdev), (uint64_t)pdev->info.vram_vis_size_kb * 1024);
}

static uint64_t
radv_get_vram_size(struct radv_physical_device *pdev)
{
   uint64_t total_size = radv_get_adjusted_vram_size(pdev);
   return total_size - MIN2(total_size, (uint64_t)pdev->info.vram_vis_size_kb * 1024);
}

static bool
radv_xclipse_pal_heaps(const struct radv_physical_device *pdev)
{
   return quasar_soc_is_supported_xclipse(pdev->info.xclipse_model) &&
          quasar_cached_integer("RADV_XCLIPSE_PAL_HEAPS", "debug.radv_xclipse_pal_heaps", 10, 0) != 0;
}


static void
radv_physical_device_init_mem_types(struct radv_physical_device *pdev)
{
   uint64_t visible_vram_size = radv_get_visible_vram_size(pdev);
   uint64_t vram_size = radv_get_vram_size(pdev);
   uint64_t gtt_size = (uint64_t)pdev->info.gart_size_kb * 1024;
   int vram_index = -1, visible_vram_index = -1, gart_index = -1;

   pdev->memory_properties.memoryHeapCount = 0;
   pdev->heaps = 0;
   pdev->quasar_heaps = (struct quasar_memory_heap_indices){-1, -1};

   if (!pdev->info.has_dedicated_vram) {
      const uint64_t total_size = gtt_size + visible_vram_size;

      if (pdev->drirc.performance.enable_unified_heap_on_apu) {
         /* Some applications seem better when the driver exposes only one heap of VRAM on APUs. */
         visible_vram_size = total_size;
         gtt_size = 0;
      } else {
         /* On APUs, the carveout is usually too small for games that request a minimum VRAM size
          * greater than it. To workaround this, we compute the total available memory size (GTT +
          * visible VRAM size) and report 2/3 as VRAM and 1/3 as GTT.
          */
         visible_vram_size = align64((total_size * 2) / 3, pdev->info.gart_page_size);
         gtt_size = total_size - visible_vram_size;
      }

      vram_size = 0;
   } else {
      if (pdev->info.all_vram_visible && pdev->drirc.debug.hide_rebar_on_dgpu) {
         const uint32_t carveout_size = 256 * 1024 * 1024; /* 256 MiB for virtual carveout */

         vram_size = visible_vram_size - carveout_size;
         visible_vram_size = carveout_size;
      }
   }

   /* Only get a VRAM heap if it is significant, not if it is a 16 MiB
    * remainder above visible VRAM. */
   if (vram_size > 0 && vram_size * 9 >= visible_vram_size) {
      vram_index = pdev->memory_properties.memoryHeapCount++;
      pdev->heaps |= RADV_HEAP_VRAM;
      pdev->memory_properties.memoryHeaps[vram_index] = (VkMemoryHeap){
         .size = vram_size,
         .flags = VK_MEMORY_HEAP_DEVICE_LOCAL_BIT,
      };
   }

   if (gtt_size > 0) {
      gart_index = pdev->memory_properties.memoryHeapCount++;
      pdev->heaps |= RADV_HEAP_GTT;
      /* Xclipse (vram_size_kb == 0): GTT is the only heap and it is the GPU's memory, so label it
       * DEVICE_LOCAL like the vendor does. Without it no type is DEVICE_LOCAL and Mesa WSI
       * (wsi_select_memory_type) aborts in Winlator/GameNative. */
      const bool xclipse_gtt_only = pdev->info.gfx11_shader_core && vram_index < 0 && !visible_vram_size;
      pdev->memory_properties.memoryHeaps[gart_index] = (VkMemoryHeap){
         .size = gtt_size,
         .flags = xclipse_gtt_only ? VK_MEMORY_HEAP_DEVICE_LOCAL_BIT : 0,
      };
   }

   if (visible_vram_size) {
      visible_vram_index = pdev->memory_properties.memoryHeapCount++;
      pdev->heaps |= RADV_HEAP_VRAM_VIS;
      pdev->memory_properties.memoryHeaps[visible_vram_index] = (VkMemoryHeap){
         .size = visible_vram_size,
         .flags = VK_MEMORY_HEAP_DEVICE_LOCAL_BIT,
      };
   }

   unsigned type_count = 0;

   if (vram_index >= 0 || visible_vram_index >= 0) {
      pdev->memory_domains[type_count] = RADEON_DOMAIN_VRAM;
      pdev->memory_flags[type_count] = RADEON_FLAG_NO_CPU_ACCESS;
      pdev->memory_properties.memoryTypes[type_count++] = (VkMemoryType){
         .propertyFlags = VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT,
         .heapIndex = vram_index >= 0 ? vram_index : visible_vram_index,
      };

      pdev->memory_domains[type_count] = RADEON_DOMAIN_VRAM;
      pdev->memory_flags[type_count] = RADEON_FLAG_NO_CPU_ACCESS | RADEON_FLAG_32BIT;
      pdev->memory_properties.memoryTypes[type_count++] = (VkMemoryType){
         .propertyFlags = VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT,
         .heapIndex = vram_index >= 0 ? vram_index : visible_vram_index,
      };
   }

   if (gart_index >= 0) {
      pdev->memory_domains[type_count] = RADEON_DOMAIN_GTT;
      pdev->memory_flags[type_count] = RADEON_FLAG_GTT_WC | RADEON_FLAG_CPU_ACCESS;
      pdev->memory_properties.memoryTypes[type_count++] = (VkMemoryType){
         .propertyFlags = VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
         .heapIndex = gart_index,
      };
   }
   if (visible_vram_index >= 0) {
      pdev->memory_domains[type_count] = RADEON_DOMAIN_VRAM;
      pdev->memory_flags[type_count] = RADEON_FLAG_CPU_ACCESS;
      pdev->memory_properties.memoryTypes[type_count++] = (VkMemoryType){
         .propertyFlags = VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT | VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT |
                          VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
         .heapIndex = visible_vram_index,
      };

      pdev->memory_domains[type_count] = RADEON_DOMAIN_VRAM;
      pdev->memory_flags[type_count] = RADEON_FLAG_CPU_ACCESS | RADEON_FLAG_32BIT;
      pdev->memory_properties.memoryTypes[type_count++] = (VkMemoryType){
         .propertyFlags = VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT | VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT |
                          VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
         .heapIndex = visible_vram_index,
      };
   }

   if (gart_index >= 0) {
      pdev->memory_domains[type_count] = RADEON_DOMAIN_GTT;
      pdev->memory_flags[type_count] = RADEON_FLAG_CPU_ACCESS;
      pdev->memory_properties.memoryTypes[type_count++] = (VkMemoryType){
         .propertyFlags = VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT |
                          VK_MEMORY_PROPERTY_HOST_CACHED_BIT,
         .heapIndex = gart_index,
      };

      pdev->memory_domains[type_count] = RADEON_DOMAIN_GTT;
      pdev->memory_flags[type_count] = RADEON_FLAG_CPU_ACCESS | RADEON_FLAG_32BIT;
      pdev->memory_properties.memoryTypes[type_count++] = (VkMemoryType){
         .propertyFlags = VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT |
                          VK_MEMORY_PROPERTY_HOST_CACHED_BIT,
         .heapIndex = gart_index,
      };

   }

   pdev->memory_properties.memoryTypeCount = type_count;
   int created_local_type = -1;
   if (gart_index >= 0 && quasar_memory_localize(&pdev->memory_properties, gart_index,
                                                pdev->info.gfx11_shader_core, &created_local_type)) {
      if (created_local_type >= 0) {
         pdev->memory_domains[created_local_type] = RADEON_DOMAIN_GTT;
         pdev->memory_flags[created_local_type] = RADEON_FLAG_NO_CPU_ACCESS;
      }
      type_count = pdev->memory_properties.memoryTypeCount;
   }

   if (pdev->xclipse_secure_heap && radv_tmz_enabled(pdev)) {
      const unsigned secure_heap = pdev->memory_properties.memoryHeapCount++;
      pdev->quasar_heaps.secure = secure_heap;
      pdev->memory_properties.memoryHeaps[secure_heap] = (VkMemoryHeap){
         .size = 64ull << 20,
         .flags = VK_MEMORY_HEAP_DEVICE_LOCAL_BIT,
      };
      for (unsigned i = 0; i < 2; i++) {
         pdev->memory_domains[type_count] = RADEON_DOMAIN_GTT;
         pdev->memory_flags[type_count] = RADEON_FLAG_ENCRYPTED | RADEON_FLAG_NO_CPU_ACCESS |
                                          (i ? RADEON_FLAG_32BIT : 0);
         pdev->memory_properties.memoryTypes[type_count++] = (VkMemoryType){
            .propertyFlags = VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT | VK_MEMORY_PROPERTY_PROTECTED_BIT,
            .heapIndex = secure_heap,
         };
      }
      pdev->memory_properties.memoryTypeCount = type_count;
   } else if (radv_tmz_enabled(pdev)) {
      if (vram_index >= 0 || visible_vram_index >= 0) {
         pdev->memory_domains[type_count] = RADEON_DOMAIN_VRAM;
         pdev->memory_flags[type_count] = RADEON_FLAG_ENCRYPTED | RADEON_FLAG_NO_CPU_ACCESS;
         pdev->memory_properties.memoryTypes[type_count++] = (VkMemoryType){
            .propertyFlags = VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT | VK_MEMORY_PROPERTY_PROTECTED_BIT,
            .heapIndex = vram_index >= 0 ? vram_index : visible_vram_index,
         };

         pdev->memory_domains[type_count] = RADEON_DOMAIN_VRAM;
         pdev->memory_flags[type_count] = RADEON_FLAG_ENCRYPTED | RADEON_FLAG_NO_CPU_ACCESS | RADEON_FLAG_32BIT;
         pdev->memory_properties.memoryTypes[type_count++] = (VkMemoryType){
            .propertyFlags = VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT | VK_MEMORY_PROPERTY_PROTECTED_BIT,
            .heapIndex = vram_index >= 0 ? vram_index : visible_vram_index,
         };
      }

      if (visible_vram_index >= 0) {
         pdev->memory_domains[type_count] = RADEON_DOMAIN_VRAM;
         pdev->memory_flags[type_count] = RADEON_FLAG_ENCRYPTED;
         pdev->memory_properties.memoryTypes[type_count++] = (VkMemoryType){
            .propertyFlags = VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT | VK_MEMORY_PROPERTY_PROTECTED_BIT,
            .heapIndex = visible_vram_index,
         };

         pdev->memory_domains[type_count] = RADEON_DOMAIN_VRAM;
         pdev->memory_flags[type_count] = RADEON_FLAG_ENCRYPTED | RADEON_FLAG_32BIT;
         pdev->memory_properties.memoryTypes[type_count++] = (VkMemoryType){
            .propertyFlags = VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT | VK_MEMORY_PROPERTY_PROTECTED_BIT,
            .heapIndex = visible_vram_index,
         };
      }

      if (gart_index >= 0) {
         pdev->memory_domains[type_count] = RADEON_DOMAIN_GTT;
         pdev->memory_flags[type_count] = RADEON_FLAG_ENCRYPTED;
         pdev->memory_properties.memoryTypes[type_count++] = (VkMemoryType){
            .propertyFlags = VK_MEMORY_PROPERTY_PROTECTED_BIT,
            .heapIndex = gart_index,
         };

         pdev->memory_domains[type_count] = RADEON_DOMAIN_GTT;
         pdev->memory_flags[type_count] = RADEON_FLAG_ENCRYPTED | RADEON_FLAG_32BIT;
         pdev->memory_properties.memoryTypes[type_count++] = (VkMemoryType){
            .propertyFlags = VK_MEMORY_PROPERTY_PROTECTED_BIT,
            .heapIndex = gart_index,
         };
      }

      pdev->memory_properties.memoryTypeCount = type_count;
   }

   if (radv_device_coherent_memory_enabled(pdev)) {
      for (int i = 0; i < pdev->memory_properties.memoryTypeCount; i++) {
         VkMemoryType mem_type = pdev->memory_properties.memoryTypes[i];

         if (((mem_type.propertyFlags & (VK_MEMORY_PROPERTY_HOST_COHERENT_BIT | VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT)) ||
              mem_type.propertyFlags == VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT) &&
             !(pdev->memory_flags[i] & RADEON_FLAG_32BIT)) {

            VkMemoryPropertyFlags property_flags = mem_type.propertyFlags | VK_MEMORY_PROPERTY_DEVICE_COHERENT_BIT_AMD |
                                                   VK_MEMORY_PROPERTY_DEVICE_UNCACHED_BIT_AMD;

            pdev->memory_domains[type_count] = pdev->memory_domains[i];
            pdev->memory_flags[type_count] = pdev->memory_flags[i] | RADEON_FLAG_GL2_BYPASS;
            pdev->memory_properties.memoryTypes[type_count++] = (VkMemoryType){
               .propertyFlags = property_flags,
               .heapIndex = mem_type.heapIndex,
            };
         }
      }
      pdev->memory_properties.memoryTypeCount = type_count;
   }

   struct quasar_memory_alias alias;
   if (gart_index >= 0 && vram_index < 0 && visible_vram_index < 0 && radv_xclipse_pal_heaps(pdev) &&
       quasar_memory_append_alias(&pdev->memory_properties, gart_index, &alias)) {
      pdev->quasar_heaps.alias = alias.heap;
      for (unsigned i = 0; i < 2; ++i) {
         pdev->memory_domains[alias.first_type + i] = pdev->memory_domains[alias.source_types[i]];
         pdev->memory_flags[alias.first_type + i] = pdev->memory_flags[alias.source_types[i]];
      }
      type_count = pdev->memory_properties.memoryTypeCount;
   }

   for (unsigned i = 0; i < type_count; ++i) {
      if (pdev->memory_flags[i] & RADEON_FLAG_32BIT)
         pdev->memory_types_32bit |= BITFIELD_BIT(i);
      if (pdev->memory_flags[i] & RADEON_FLAG_CPU_ACCESS)
         pdev->memory_types_host_visible |= BITFIELD_BIT(i);
      if (pdev->memory_flags[i] & RADEON_FLAG_ENCRYPTED)
         pdev->memory_types_protected |= BITFIELD_BIT(i);
      if (pdev->memory_flags[i] & RADEON_FLAG_GL2_BYPASS)
         pdev->memory_types_device_coherent |= BITFIELD_BIT(i);
   }

   pdev->memory_types_import = UINT32_MAX;
   if (pdev->info.xclipse_model == AC_XCLIPSE_940) {
      const char *value = getenv("RADV_XCLIPSE_IMPORT_HOST_VISIBLE");
      bool allow_host_visible = value && atoi(value);
#if DETECT_OS_ANDROID
      if (!value) {
         char prop[92] = {0};
         quasar_read_property("debug.radv_xclipse_import_host_visible", prop, sizeof(prop));
         allow_host_visible = atoi(prop);
      }
#endif
      if (!allow_host_visible)
         pdev->memory_types_import = BITFIELD_MASK(type_count) & ~pdev->memory_types_host_visible;
   }
}

static void
radv_get_binning_settings(const struct radv_physical_device *pdev, struct radv_binning_settings *settings)
{
   if ((pdev->info.has_dedicated_vram && pdev->info.max_render_backends > 4) || pdev->info.gfx_level >= GFX10) {
      /* Using higher settings on GFX10+ can cause random GPU hangs. */
      settings->context_states_per_bin = 1;
      settings->persistent_states_per_bin = 1;
   } else {
      settings->context_states_per_bin = pdev->info.has_gfx9_scissor_bug ? 1 : 3;
      settings->persistent_states_per_bin = 1;
   }

   settings->fpovs_per_batch = 63;
}

bool
radv_msrtss_enabled(const struct radv_physical_device *pdev)
{
#ifdef VK_USE_PLATFORM_ANDROID_KHR
   return true;
#else
   const struct radv_instance *instance = radv_physical_device_instance(pdev);

   return instance->experimental_flags & RADV_EXPERIMENTAL_MSRTSS;
#endif
}

/* Device extensions added by the 250-extension candidate (patches 0043/0044). They were built
 * but not exercised on the device together, so they can be hidden again without a rebuild:
 * RADV_XCLIPSE_DISABLE_EXTENSIONS, or `setprop debug.radv_xclipse_noext`, takes a list of
 * extension names separated by commas, spaces or semicolons, with or without the "VK_" prefix.
 * The token "batch250" hides this whole batch and gives back the extensions3 list. */
static const char *const radv_xclipse_batch250[] = {
   "VK_VALVE_buffer_device_address_allocation_alignment",
   "VK_VALVE_descriptor_set_host_mapping",
   "VK_NV_descriptor_pool_overallocation",
   "VK_KHR_pipeline_library_group_handles",
   "VK_EXT_frame_boundary",
   "VK_EXT_image_tiling_control",
   "VK_EXT_subpass_merge_feedback",
   "VK_EXT_vertex_attribute_robustness",
   "VK_EXT_shader_subgroup_partitioned",
   "VK_AMD_rasterization_order",
   "VK_AMD_pipeline_compiler_control",
   "VK_AMD_shader_info",
   "VK_AMD_shader_fragment_mask",
   "VK_IMG_filter_linear_2d",
   "VK_MSFT_layered_driver",
   "VK_QCOM_render_pass_store_ops",
   "VK_SEC_amigo_profiling",
   "VK_SEC_pipeline_cache_incremental_mode",
   "VK_SEC_throttle_hint",
   "VK_NV_copy_memory_indirect",
   "VK_NV_dedicated_allocation",
   "VK_NV_dedicated_allocation_image_aliasing",
   "VK_NV_linear_color_attachment",
   "VK_NV_shader_subgroup_partitioned",
};

/* Extensions shared with the 940 through existing generic implementations. */
static const char *const radv_xclipse_portable_extensions[] = {
   "VK_EXT_image_tiling_control",
   "VK_EXT_subpass_merge_feedback",
   "VK_EXT_vertex_attribute_robustness",
   "VK_EXT_shader_subgroup_partitioned",
   "VK_EXT_pipeline_properties",
   "VK_AMD_rasterization_order",
   "VK_AMD_pipeline_compiler_control",
   "VK_IMG_filter_linear_2d",
   "VK_MSFT_layered_driver",
   "VK_QCOM_render_pass_store_ops",
   "VK_SEC_pipeline_cache_incremental_mode",
   "VK_SEC_throttle_hint",
   "VK_NV_copy_memory_indirect",
   "VK_NV_descriptor_pool_overallocation",
   "VK_NV_dedicated_allocation",
   "VK_NV_dedicated_allocation_image_aliasing",
   "VK_NV_linear_color_attachment",
   "VK_NV_shader_subgroup_partitioned",
   "VK_NV_fragment_shader_barycentric",
   "VK_VALVE_buffer_device_address_allocation_alignment",
   "VK_VALVE_descriptor_set_host_mapping",
};

static void
radv_xclipse_hide_extension(struct vk_device_extension_table *ext, const char *name)
{
   for (unsigned i = 0; i < VK_DEVICE_EXTENSION_COUNT; i++) {
      const char *ext_name = vk_device_extensions[i].extensionName;
      if (!strcmp(ext_name, name) || !strcmp(ext_name + 3, name)) {
         ext->extensions[i] = false;
         return;
      }
   }
}

static void
radv_xclipse_hide_extensions(struct vk_device_extension_table *ext)
{
   char list[1024] = {0};
   const char *e = getenv("RADV_XCLIPSE_DISABLE_EXTENSIONS");
   if (e && e[0])
      snprintf(list, sizeof(list), "%s", e);
#if DETECT_OS_ANDROID
   else
      quasar_read_property("debug.radv_xclipse_noext", list, sizeof(list));
#endif

   char *save = NULL;
   for (char *tok = strtok_r(list, ", ;", &save); tok; tok = strtok_r(NULL, ", ;", &save)) {
      if (!strcmp(tok, "batch250")) {
         for (unsigned i = 0; i < ARRAY_SIZE(radv_xclipse_batch250); i++)
            radv_xclipse_hide_extension(ext, radv_xclipse_batch250[i]);
      } else if (!strcmp(tok, "portable")) {
         for (unsigned i = 0; i < ARRAY_SIZE(radv_xclipse_portable_extensions); i++)
            radv_xclipse_hide_extension(ext, radv_xclipse_portable_extensions[i]);
      } else {
         radv_xclipse_hide_extension(ext, tok);
      }
   }
}

static bool
radv_quasar_extensions_enabled(const struct radv_physical_device *pdev)
{
   if (pdev->info.xclipse_model != AC_XCLIPSE_940)
      return false;
   const char *option = getenv("RADV_QUASAR_EXPERIMENTAL_EXTENSIONS");
#ifdef __ANDROID__
   char value[92];
   if (!option && quasar_read_property("debug.radv_quasar_extensions", value, sizeof(value)) > 0)
      return strcmp(value, "1") == 0;
#endif
   /* This package explicitly opts in on Xclipse 940; explicit 0 still disables. */
   return !option || strcmp(option, "1") == 0;
}

static void
radv_physical_device_get_supported_extensions(const struct radv_physical_device *pdev,
                                              struct vk_device_extension_table *out_ext)
{
   const struct radv_instance *instance = radv_physical_device_instance(pdev);
   const struct vk_device_extension_table ext = {
      .KHR_8bit_storage = true,
      .KHR_16bit_storage = true,
      .KHR_acceleration_structure = radv_enable_rt(pdev),
      .KHR_calibrated_timestamps = radv_calibrated_timestamps_enabled(pdev),
      .KHR_compute_shader_derivatives = true,
      .KHR_cooperative_matrix = radv_cooperative_matrix_enabled(pdev),
      .KHR_bind_memory2 = true,
      .KHR_buffer_device_address = true,
      .KHR_copy_commands2 = true,
      .KHR_copy_memory_indirect = pdev->info.gfx_level >= GFX8,
      .KHR_create_renderpass2 = true,
      .KHR_dedicated_allocation = true,
      .KHR_deferred_host_operations = true,
      .KHR_depth_clamp_zero_one = true,
      .KHR_depth_stencil_resolve = true,
      .KHR_descriptor_update_template = true,
      .KHR_device_address_commands = true,
      .KHR_device_fault = true,
      .KHR_device_group = true,
      .KHR_draw_indirect_count = true,
      .KHR_driver_properties = true,
      .KHR_dynamic_rendering = true,
      .KHR_dynamic_rendering_local_read = true,
      .KHR_extended_flags = true,
      .KHR_external_fence = true,
      .KHR_external_fence_fd = true,
      .KHR_external_memory = true,
      .KHR_external_memory_fd = true,
      .KHR_external_semaphore = true,
      .KHR_external_semaphore_fd = true,
      .KHR_format_feature_flags2 = true,
      .KHR_fragment_shader_barycentric = pdev->info.gfx_level >= GFX10_3,
      .KHR_fragment_shading_rate = pdev->info.gfx_level >= GFX10_3,
      .KHR_get_memory_requirements2 = true,
      .KHR_global_priority = true,
      .KHR_image_format_list = true,
      .KHR_imageless_framebuffer = true,
#ifdef RADV_USE_WSI_PLATFORM
      .KHR_incremental_present = true,
#endif
      .KHR_index_type_uint8 = pdev->info.gfx_level >= GFX8,
      .KHR_internally_synchronized_queues = true,
      .KHR_line_rasterization = true,
      .KHR_load_store_op_none = true,
      .KHR_maintenance1 = true,
      .KHR_maintenance2 = true,
      .KHR_maintenance3 = true,
      .KHR_maintenance4 = true,
      .KHR_maintenance5 = true,
      .KHR_maintenance6 = true,
      .KHR_maintenance7 = true,
      .KHR_maintenance8 = true,
      .KHR_maintenance9 = true,
      .KHR_maintenance10 = true,
      .KHR_maintenance11 = true,
      .KHR_maintenance12 = true,
      .KHR_map_memory2 = true,
      .KHR_multiview = true,
      .KHR_performance_query = radv_perf_query_supported(pdev),
      .KHR_pipeline_binary = true,
      .KHR_pipeline_executable_properties = true,
      .KHR_pipeline_library = true,
      .KHR_pipeline_library_group_handles = pdev->info.xclipse_model == AC_XCLIPSE_940 && radv_enable_rt(pdev),
#ifdef RADV_USE_WSI_PLATFORM
      .KHR_present_id = true,
      .KHR_present_id2 = true,
      .KHR_present_wait = pdev->info.has_timeline_syncobj,
      .KHR_present_wait2 = true,
#endif
      .KHR_push_descriptor = true,
      .KHR_ray_query = radv_enable_rt(pdev),
      .KHR_ray_tracing_maintenance1 = radv_enable_rt(pdev),
      .KHR_ray_tracing_pipeline = radv_enable_rt(pdev),
      .KHR_ray_tracing_position_fetch = radv_enable_rt(pdev),
      .KHR_relaxed_block_layout = true,
      .KHR_robustness2 = true,
      .KHR_sampler_mirror_clamp_to_edge = true,
      .KHR_sampler_ycbcr_conversion = true,
      .KHR_separate_depth_stencil_layouts = true,
      .KHR_shader_abort = radv_shader_abort_enabled(pdev),
      .KHR_shader_atomic_int64 = true,
      .KHR_shader_bfloat16 = radv_bfloat16_enabled(pdev),
      .KHR_shader_clock = true,
      .KHR_shader_constant_data = true,
      .KHR_shader_draw_parameters = true,
      .KHR_shader_expect_assume = true,
      .KHR_shader_float16_int8 = true,
      .KHR_shader_float_controls = true,
      .KHR_shader_float_controls2 = true,
      .KHR_shader_fma = true,
      .KHR_shader_integer_dot_product = true,
      .KHR_shader_maximal_reconvergence = true,
      .KHR_shader_non_semantic_info = true,
      .KHR_shader_quad_control = true,
      .KHR_shader_relaxed_extended_instruction = true,
      .KHR_shader_subgroup_extended_types = true,
      .KHR_shader_subgroup_rotate = true,
      .KHR_shader_subgroup_uniform_control_flow = true,
      .KHR_shader_terminate_invocation = true,
      .KHR_shader_untyped_pointers = true,
      .KHR_spirv_1_4 = true,
      .KHR_storage_buffer_storage_class = true,
#ifdef RADV_USE_WSI_PLATFORM
      .KHR_swapchain = true,
      .KHR_swapchain_maintenance1 = true,
      .KHR_swapchain_mutable_format = true,
#endif
      .KHR_synchronization2 = true,
      .KHR_timeline_semaphore = pdev->info.has_timeline_syncobj,
      .KHR_unified_image_layouts = pdev->info.gfx_level >= GFX11 || pdev->info.xclipse_model == AC_XCLIPSE_940,
      .KHR_uniform_buffer_standard_layout = true,
      .KHR_variable_pointers = true,
      .KHR_vertex_attribute_divisor = true,
      .KHR_video_maintenance1 = pdev->video_decode_enabled || pdev->video_encode_enabled,
      .KHR_video_maintenance2 = pdev->video_decode_enabled || pdev->video_encode_enabled,
      .KHR_video_queue = pdev->video_decode_enabled || pdev->video_encode_enabled,
      .KHR_video_decode_av1 =
         VIDEO_CODEC_AV1DEC && pdev->video_decode_enabled && pdev->info.video_caps.dec[AC_VIDEO_CODEC_AV1].supported,
      .KHR_video_decode_queue = pdev->video_decode_enabled,
      .KHR_video_decode_h264 =
         VIDEO_CODEC_H264DEC && pdev->video_decode_enabled && pdev->info.video_caps.dec[AC_VIDEO_CODEC_AVC].supported,
      .KHR_video_decode_h265 =
         VIDEO_CODEC_H265DEC && pdev->video_decode_enabled && pdev->info.video_caps.dec[AC_VIDEO_CODEC_HEVC].supported,
      .KHR_video_decode_vp9 = VIDEO_CODEC_VP9DEC && pdev->video_decode_enabled &&
                              pdev->info.video_caps.dec[AC_VIDEO_CODEC_VP9].supported &&
                              pdev->info.video_caps.dec[AC_VIDEO_CODEC_VP9].vp9.uncompressed_header_offset,
      .KHR_video_encode_h264 =
         VIDEO_CODEC_H264ENC && pdev->video_encode_enabled && pdev->info.video_caps.enc[AC_VIDEO_CODEC_AVC].supported,
      .KHR_video_encode_h265 =
         VIDEO_CODEC_H265ENC && pdev->video_encode_enabled && pdev->info.video_caps.enc[AC_VIDEO_CODEC_HEVC].supported,
      .KHR_video_encode_av1 =
         VIDEO_CODEC_AV1ENC && pdev->video_encode_enabled && pdev->info.video_caps.enc[AC_VIDEO_CODEC_AV1].supported,
      .KHR_video_encode_feedback2 = pdev->video_encode_enabled &&
                                    pdev->info.video_caps.enc[AC_VIDEO_CODEC_AVC].feedback.avg_qp &&
                                    pdev->info.video_caps.enc[AC_VIDEO_CODEC_AVC].feedback.partition_count,
      .KHR_video_encode_intra_refresh = pdev->video_encode_enabled,
      .KHR_video_encode_quantization_map =
         pdev->video_encode_enabled && pdev->info.video_caps.enc[AC_VIDEO_CODEC_AVC].qp_map,
      .KHR_video_encode_queue = pdev->video_encode_enabled,
      .KHR_vulkan_memory_model = true,
      .KHR_workgroup_memory_explicit_layout = true,
      .KHR_zero_initialize_workgroup_memory = true,
      .EXT_4444_formats = true,
      .EXT_attachment_feedback_loop_dynamic_state = true,
      .EXT_attachment_feedback_loop_layout = true,
      .EXT_border_color_swizzle = pdev->info.gfx_level >= GFX10,
      .EXT_buffer_device_address = true,
      .EXT_calibrated_timestamps = radv_calibrated_timestamps_enabled(pdev),
      .EXT_color_write_enable = true,
      .EXT_conditional_rendering = true,
      .EXT_conservative_rasterization = pdev->info.gfx_level >= GFX9,
      .EXT_cooperative_matrix_maintenance1 = radv_cooperative_matrix_enabled(pdev),
      .EXT_custom_border_color = true,
      .EXT_custom_resolve = true,
      .EXT_debug_marker = (instance->vk.trace_mode & RADV_TRACE_MODE_RGP) ||
                          pdev->info.xclipse_model == AC_XCLIPSE_940,
      .EXT_frame_boundary = quasar_soc_is_supported_xclipse(pdev->info.xclipse_model),
      .EXT_image_tiling_control = quasar_soc_is_supported_xclipse(pdev->info.xclipse_model),
      .EXT_subpass_merge_feedback = quasar_soc_is_supported_xclipse(pdev->info.xclipse_model),
      .EXT_vertex_attribute_robustness = quasar_soc_is_supported_xclipse(pdev->info.xclipse_model),
      .EXT_shader_subgroup_partitioned = quasar_soc_is_supported_xclipse(pdev->info.xclipse_model),
      .EXT_depth_bias_control = true,
      .EXT_depth_clamp_zero_one = true,
      .EXT_depth_clamp_control = true,
      .EXT_depth_clip_control = true,
      .EXT_depth_clip_enable = true,
      .EXT_depth_range_unrestricted = true,
      .EXT_descriptor_buffer = true,
      .EXT_descriptor_heap = !(RADV_DEBUG(instance, NO_HEAP)),
      .EXT_descriptor_indexing = true,
      .EXT_device_address_binding_report = true,
      .EXT_device_fault = true,
      .EXT_device_generated_commands = pdev->info.gfx_level >= GFX8,
      .EXT_device_memory_report = true,
      .EXT_discard_rectangles = true,
#ifdef VK_USE_PLATFORM_DISPLAY_KHR
      .EXT_display_control = true,
#endif
      .EXT_dynamic_rendering_unused_attachments = true,
      .EXT_extended_dynamic_state = true,
      .EXT_extended_dynamic_state2 = true,
      .EXT_extended_dynamic_state3 = true,
      .EXT_external_memory_acquire_unmodified = true,
      .EXT_external_memory_dma_buf = true,
      .EXT_external_memory_host = pdev->info.has_userptr,
      .EXT_external_semaphore_drm_syncobj = true,
      .EXT_fragment_shader_interlock = radv_has_pops(pdev),
      .EXT_global_priority = true,
      .EXT_global_priority_query = true,
      .EXT_graphics_pipeline_library = !pdev->use_llvm && !(RADV_DEBUG(instance, NO_GPL)),
      .EXT_hdr_metadata = true,
      .EXT_host_image_copy = radv_host_image_copy_enabled(pdev),
      .EXT_host_query_reset = true,
      .EXT_image_2d_view_of_3d = true,
      .EXT_image_compression_control = radv_compression_control_enabled(pdev),
#ifdef RADV_USE_WSI_PLATFORM
      .EXT_image_compression_control_swapchain = radv_compression_control_enabled(pdev),
#endif
      .EXT_image_drm_format_modifier = true,
      .EXT_image_robustness = true,
      .EXT_image_sliced_view_of_3d = pdev->info.gfx_level >= GFX10,
      .EXT_image_tiling_control = true,
      .EXT_image_view_min_lod = true,
      .EXT_index_type_uint8 = pdev->info.gfx_level >= GFX8,
      .EXT_inline_uniform_block = true,
      .EXT_legacy_vertex_attributes = !pdev->use_llvm,
      .EXT_line_rasterization = true,
      .EXT_load_store_op_none = true,
      .EXT_map_memory_placed = pdev->info.xclipse_model != AC_XCLIPSE_530,
      .EXT_memory_budget = true,
      .EXT_memory_priority = true,
      .EXT_mesh_shader = radv_taskmesh_enabled(pdev),
      .IMG_format_pvrtc = radv_xclipse_pvrtc1_format(pdev, VK_FORMAT_PVRTC1_4BPP_UNORM_BLOCK_IMG),
      .EXT_multi_draw = true,
      .EXT_multisampled_render_to_single_sampled = radv_msrtss_enabled(pdev),
      .EXT_mutable_descriptor_type = true, /* Trivial promotion from VALVE. */
      .EXT_nested_command_buffer = true,
      .EXT_non_seamless_cube_map = true,
      .EXT_pci_bus_info = true,
#ifndef _WIN32
      .EXT_physical_device_drm = true,
#endif
      .EXT_pipeline_creation_cache_control = true,
      .EXT_pipeline_creation_feedback = true,
      .EXT_pipeline_library_group_handles = radv_enable_rt(pdev),
      .EXT_pipeline_properties = quasar_soc_is_supported_xclipse(pdev->info.xclipse_model),
      .EXT_pipeline_protected_access = radv_tmz_enabled(pdev),
      .EXT_pipeline_robustness = !pdev->use_llvm,
      .EXT_post_depth_coverage = pdev->info.gfx_level >= GFX10,
#ifdef RADV_USE_WSI_PLATFORM
      /* KHR_calibrated_timestamps is a requirement to expose EXT_present_timing. */
      .EXT_present_timing = radv_calibrated_timestamps_enabled(pdev),
#endif
      .EXT_primitive_restart_index = true,
      .EXT_primitive_topology_list_restart = true,
      .EXT_primitives_generated_query = true,
      .EXT_private_data = true,
      .EXT_provoking_vertex = true,
      .EXT_queue_family_foreign = true,
      .EXT_robustness2 = true,
      .EXT_sample_locations = true,
      .EXT_sampler_filter_minmax = radv_filter_minmax_enabled(pdev),
      .EXT_scalar_block_layout = true,
      .EXT_separate_stencil_usage = true,
      .EXT_shader_atomic_float = true,
      .EXT_shader_atomic_float2 = true,
      .EXT_shader_demote_to_helper_invocation = true,
      .EXT_shader_early_and_late_fragment_tests = true,
      .EXT_shader_float8 = pdev->info.gfx_level >= GFX11_7 && !pdev->use_llvm,
      .EXT_shader_image_atomic_int64 = true,
      .EXT_shader_module_identifier = true,
      .EXT_shader_object = !pdev->use_llvm && !(RADV_DEBUG(instance, NO_ESO)),
      .EXT_shader_replicated_composites = true,
      .EXT_shader_split_barrier = radv_split_barrier_enabled(pdev),
      .EXT_shader_stencil_export = true,
      .EXT_shader_subgroup_ballot = true,
      .EXT_shader_subgroup_vote = true,
      .EXT_shader_uniform_buffer_unsized_array = true,
      .EXT_shader_viewport_index_layer = true,
      .EXT_subgroup_size_control = true,
#ifdef RADV_USE_WSI_PLATFORM
      .EXT_swapchain_maintenance1 = true,
#endif
      .EXT_texel_buffer_alignment = true,
      .EXT_tooling_info = true,
      .EXT_transform_feedback = true,
      .EXT_vertex_address_binding_unrestricted = true,
      .EXT_vertex_attribute_divisor = true,
      .EXT_vertex_input_dynamic_state = !pdev->use_llvm,
      .EXT_ycbcr_2plane_444_formats = true,
      .EXT_ycbcr_image_arrays = true,
      .EXT_zero_initialize_device_memory = true,
      .AMD_anti_lag = true,
      .AMD_buffer_marker = true,
      .AMD_device_coherent_memory = radv_device_coherent_memory_enabled(pdev),
      .AMD_draw_indirect_count = true,
      .AMD_gcn_shader = true,
      .AMD_gpa_interface = quasar_soc_is_supported_xclipse(pdev->info.xclipse_model),
      .AMD_gpu_shader_half_float = pdev->info.compiler_info.has_packed_math_16bit,
      .AMD_gpu_shader_int16 = pdev->info.compiler_info.has_packed_math_16bit,
      .AMD_memory_overallocation_behavior = true,
      .AMD_mixed_attachment_samples = true,
      .AMD_rasterization_order = pdev->info.has_out_of_order_rast || quasar_soc_is_supported_xclipse(pdev->info.xclipse_model),
      .AMD_pipeline_compiler_control = quasar_soc_is_supported_xclipse(pdev->info.xclipse_model),
      .AMD_shader_info = quasar_soc_is_supported_xclipse(pdev->info.xclipse_model),
      .AMD_shader_ballot = true,
      .AMD_shader_core_properties = true,
      .AMD_shader_core_properties2 = true,
      .AMD_shader_early_and_late_fragment_tests = true,
      .AMD_shader_explicit_vertex_parameter = true,
      .AMD_shader_fragment_mask = pdev->use_fmask || quasar_soc_is_supported_xclipse(pdev->info.xclipse_model),
      .AMD_shader_image_load_store_lod = true,
      .AMD_shader_trinary_minmax = true,
      .AMD_texture_gather_bias_lod = pdev->info.gfx_level < GFX11,
#ifdef VK_USE_PLATFORM_ANDROID_KHR
      .ANDROID_external_memory_android_hardware_buffer = RADV_SUPPORT_ANDROID_HARDWARE_BUFFER,
      .ANDROID_native_buffer = true,
#endif
      .GOOGLE_decorate_string = true,
#ifdef RADV_USE_WSI_PLATFORM
      .GOOGLE_display_timing = wsi_instance_supports_google_display_timing(pdev->vk.instance, &pdev->drirc.options),
#endif
      .GOOGLE_hlsl_functionality1 = true,
      .GOOGLE_user_type = true,
      .INTEL_shader_integer_functions2 = true,
      .IMG_filter_linear_2d = quasar_soc_is_supported_xclipse(pdev->info.xclipse_model),
      .MSFT_layered_driver = quasar_soc_is_supported_xclipse(pdev->info.xclipse_model),
      .QCOM_render_pass_store_ops = quasar_soc_is_supported_xclipse(pdev->info.xclipse_model),
      .SEC_amigo_profiling = quasar_soc_is_supported_xclipse(pdev->info.xclipse_model),
      .SEC_pipeline_cache_incremental_mode = quasar_soc_is_supported_xclipse(pdev->info.xclipse_model),
      .SEC_throttle_hint = quasar_soc_is_supported_xclipse(pdev->info.xclipse_model),
      .QUASAR_performance_hints = radv_quasar_extensions_enabled(pdev),
      .QUASAR_execution_hints = radv_quasar_extensions_enabled(pdev),
      .QUASAR_frame_control = radv_quasar_extensions_enabled(pdev),
      .QUASAR_performance_telemetry = radv_quasar_extensions_enabled(pdev),
      .MESA_image_alignment_control = pdev->info.gfx_level >= GFX9,
      .NV_compute_shader_derivatives = true,
      .NV_raw_access_chains = quasar_soc_is_supported_xclipse(pdev->info.xclipse_model),
      .NV_cooperative_matrix2 = radv_cooperative_matrix2_nv_enabled(pdev),
      .NV_copy_memory_indirect = quasar_soc_is_supported_xclipse(pdev->info.xclipse_model) && pdev->info.gfx_level >= GFX8,
      .NV_descriptor_pool_overallocation = quasar_soc_is_supported_xclipse(pdev->info.xclipse_model),
      .NV_dedicated_allocation = quasar_soc_is_supported_xclipse(pdev->info.xclipse_model),
      .NV_dedicated_allocation_image_aliasing = quasar_soc_is_supported_xclipse(pdev->info.xclipse_model),
      .NV_linear_color_attachment = quasar_soc_is_supported_xclipse(pdev->info.xclipse_model),
      .NV_shader_subgroup_partitioned = quasar_soc_is_supported_xclipse(pdev->info.xclipse_model),
      .NV_fragment_shader_barycentric = quasar_soc_is_supported_xclipse(pdev->info.xclipse_model) && pdev->info.gfx_level >= GFX10_3,
      /* NV extensions, lowered in NIR: a passthrough GS is rebuilt as an ordinary one,
       * gl_ViewportMask[] becomes gl_ViewportIndex (multi-bit broadcast is not implemented), and
       * the swizzle is folded into the last pre-raster stage. */
      .NV_geometry_shader_passthrough = quasar_gpu_geometry_lowering(QUASAR_GEOMETRY_PASSTHROUGH),
      .NV_viewport_array2 = quasar_gpu_geometry_lowering(QUASAR_GEOMETRY_VIEWPORT_MASK),
      .NV_viewport_swizzle = quasar_gpu_geometry_lowering(QUASAR_GEOMETRY_VIEWPORT_SWIZZLE),
      .NV_cooperative_matrix_decode_vector = radv_cooperative_matrix2_nv_enabled(pdev),
      .VALVE_mutable_descriptor_type = true,
      .VALVE_buffer_device_address_allocation_alignment = quasar_soc_is_supported_xclipse(pdev->info.xclipse_model),
      .VALVE_descriptor_set_host_mapping = quasar_soc_is_supported_xclipse(pdev->info.xclipse_model),
      .VALVE_shader_mixed_float_dot_product =
         pdev->info.compiler_info.has_accelerated_dot_product && pdev->info.gfx_level < GFX13,
      .VALVE_video_encode_rgb_conversion =
         pdev->video_encode_enabled && pdev->info.video_caps.enc[AC_VIDEO_CODEC_AVC].efc,
   };
   *out_ext = ext;
   radv_xclipse_hide_extensions(out_ext);
}

static void
radv_physical_device_get_features(const struct radv_physical_device *pdev, struct vk_features *features)
{
   const unsigned texture_caps = quasar_gpu_texture_capabilities(
      pdev->info.gfx11_shader_core, pdev->info.has_etc_support, pdev->info.xclipse_astc_ldr,
      pdev->emulate_bc, pdev->emulate_etc2, pdev->emulate_astc);
   const struct radv_instance *instance = radv_physical_device_instance(pdev);
   bool taskmesh_en = radv_taskmesh_enabled(pdev);
   bool has_perf_query = radv_perf_query_supported(pdev);
   bool has_shader_image_float_minmax = pdev->info.gfx_level <= GFX7 || pdev->info.gfx_level == GFX10 ||
                                        pdev->info.gfx_level == GFX10_3 || pdev->info.gfx_level >= GFX12;
   bool has_fragment_shader_interlock = radv_has_pops(pdev);
   const bool enable_sparse = radv_sparse_enabled(pdev);

   *features = (struct vk_features){
      .quasarPerformanceHints = radv_quasar_extensions_enabled(pdev),
      .quasarExecutionHints = radv_quasar_extensions_enabled(pdev),
      .quasarFrameControl = radv_quasar_extensions_enabled(pdev),
      .quasarFramePacingAdvice = radv_quasar_extensions_enabled(pdev),
      .quasarPerformanceTelemetry = radv_quasar_extensions_enabled(pdev),
      .frameBoundary = quasar_soc_is_supported_xclipse(pdev->info.xclipse_model),
      .imageTilingControl = quasar_soc_is_supported_xclipse(pdev->info.xclipse_model),
      .subpassMergeFeedback = quasar_soc_is_supported_xclipse(pdev->info.xclipse_model),
      .vertexAttributeRobustness = quasar_soc_is_supported_xclipse(pdev->info.xclipse_model),
      .shaderSubgroupPartitioned = quasar_soc_is_supported_xclipse(pdev->info.xclipse_model),
      .dedicatedAllocationImageAliasing = quasar_soc_is_supported_xclipse(pdev->info.xclipse_model),
      .linearColorAttachment = quasar_soc_is_supported_xclipse(pdev->info.xclipse_model),
      .pipelineCacheIncrementalMode = quasar_soc_is_supported_xclipse(pdev->info.xclipse_model),
      .throttleHint = quasar_soc_is_supported_xclipse(pdev->info.xclipse_model),
      .amigoProfiling = quasar_soc_is_supported_xclipse(pdev->info.xclipse_model),
      .pipelinePropertiesIdentifier = quasar_soc_is_supported_xclipse(pdev->info.xclipse_model),
      /* Vulkan 1.0 */
      .robustBufferAccess = true,
      .fullDrawIndexUint32 = true,
      .imageCubeArray = true,
      .independentBlend = true,
      .geometryShader = true,
      .tessellationShader = true,
      .sampleRateShading = true,
      .dualSrcBlend = true,
      .logicOp = true,
      .multiDrawIndirect = true,
      .drawIndirectFirstInstance = true,
      .depthClamp = true,
      .depthBiasClamp = true,
      .fillModeNonSolid = true,
      .depthBounds = true,
      .wideLines = true,
      .largePoints = true,
      .alphaToOne = true,
      .multiViewport = true,
      .samplerAnisotropy = true,
      .textureCompressionETC2 = (texture_caps & QUASAR_TEXTURE_ETC2) != 0,
      .textureCompressionASTC_LDR = (texture_caps & QUASAR_TEXTURE_ASTC) != 0,
      .textureCompressionBC = (texture_caps & QUASAR_TEXTURE_BC) != 0,
      .occlusionQueryPrecise = true,
      .pipelineStatisticsQuery = true,
      .vertexPipelineStoresAndAtomics = true,
      .fragmentStoresAndAtomics = true,
      .shaderTessellationAndGeometryPointSize = true,
      .shaderImageGatherExtended = true,
      .shaderStorageImageExtendedFormats = true,
      .shaderStorageImageMultisample = true,
      .shaderUniformBufferArrayDynamicIndexing = true,
      .shaderSampledImageArrayDynamicIndexing = true,
      .shaderStorageBufferArrayDynamicIndexing = true,
      .shaderStorageImageArrayDynamicIndexing = true,
      .shaderStorageImageReadWithoutFormat = true,
      .shaderStorageImageWriteWithoutFormat = true,
      .shaderClipDistance = true,
      .shaderCullDistance = true,
      .shaderFloat64 = true,
      .shaderInt64 = true,
      .shaderInt16 = true,
      .sparseBinding = enable_sparse,
      .sparseResidencyBuffer = enable_sparse,
      .sparseResidencyImage2D = enable_sparse,
      .sparseResidencyImage3D = enable_sparse && pdev->info.has_sparse_image_3d,
      .sparseResidencyAliased = enable_sparse,
      .variableMultisampleRate = true,
      .shaderResourceMinLod = enable_sparse,
      .shaderResourceResidency = enable_sparse,
      .inheritedQueries = true,

      /* Vulkan 1.1 */
      .storageBuffer16BitAccess = true,
      .uniformAndStorageBuffer16BitAccess = true,
      .storagePushConstant16 = true,
      .storageInputOutput16 = pdev->info.compiler_info.has_packed_math_16bit,
      .multiview = true,
      .multiviewGeometryShader = true,
      .multiviewTessellationShader = true,
      .variablePointersStorageBuffer = true,
      .variablePointers = true,
      .protectedMemory = radv_tmz_enabled(pdev),
      .samplerYcbcrConversion = true,
      .shaderDrawParameters = true,

      /* Vulkan 1.2 */
      .samplerMirrorClampToEdge = true,
      .drawIndirectCount = true,
      .storageBuffer8BitAccess = true,
      .uniformAndStorageBuffer8BitAccess = true,
      .storagePushConstant8 = true,
      .shaderBufferInt64Atomics = true,
      .shaderSharedInt64Atomics = true,
      .shaderFloat16 = radv_shader_fp16_enabled(pdev),
      .shaderInt8 = true,

      .descriptorIndexing = true,
      .shaderInputAttachmentArrayDynamicIndexing = true,
      .shaderUniformTexelBufferArrayDynamicIndexing = true,
      .shaderStorageTexelBufferArrayDynamicIndexing = true,
      .shaderUniformBufferArrayNonUniformIndexing = true,
      .shaderSampledImageArrayNonUniformIndexing = true,
      .shaderStorageBufferArrayNonUniformIndexing = true,
      .shaderStorageImageArrayNonUniformIndexing = true,
      .shaderInputAttachmentArrayNonUniformIndexing = true,
      .shaderUniformTexelBufferArrayNonUniformIndexing = true,
      .shaderStorageTexelBufferArrayNonUniformIndexing = true,
      .descriptorBindingUniformBufferUpdateAfterBind = true,
      .descriptorBindingSampledImageUpdateAfterBind = true,
      .descriptorBindingStorageImageUpdateAfterBind = true,
      .descriptorBindingStorageBufferUpdateAfterBind = true,
      .descriptorBindingUniformTexelBufferUpdateAfterBind = true,
      .descriptorBindingStorageTexelBufferUpdateAfterBind = true,
      .descriptorBindingUpdateUnusedWhilePending = true,
      .descriptorBindingPartiallyBound = true,
      .descriptorBindingVariableDescriptorCount = true,
      .runtimeDescriptorArray = true,

      .samplerFilterMinmax = radv_filter_minmax_enabled(pdev),
      .scalarBlockLayout = true,
      .imagelessFramebuffer = true,
      .uniformBufferStandardLayout = true,
      .shaderSubgroupExtendedTypes = true,
      .separateDepthStencilLayouts = true,
      .hostQueryReset = true,
      .timelineSemaphore = pdev->info.has_timeline_syncobj,
      .bufferDeviceAddress = true,
      .bufferDeviceAddressCaptureReplay = true,
      .bufferDeviceAddressMultiDevice = false,
      .vulkanMemoryModel = true,
      .vulkanMemoryModelDeviceScope = true,
      .vulkanMemoryModelAvailabilityVisibilityChains = false,
      .shaderOutputViewportIndex = true,
      .shaderOutputLayer = true,
      .subgroupBroadcastDynamicId = true,

      /* Vulkan 1.3 */
      .robustImageAccess = true,
      .inlineUniformBlock = true,
      .descriptorBindingInlineUniformBlockUpdateAfterBind = true,
      .pipelineCreationCacheControl = true,
      .privateData = true,
      .shaderDemoteToHelperInvocation = true,
      .shaderTerminateInvocation = true,
      .subgroupSizeControl = true,
      .computeFullSubgroups = true,
      .synchronization2 = true,
      .textureCompressionASTC_HDR = false,
      .shaderZeroInitializeWorkgroupMemory = true,
      .dynamicRendering = true,
      .shaderIntegerDotProduct = true,
      .maintenance4 = true,

      /* Vulkan 1.4 */
      .globalPriorityQuery = true,
      .shaderSubgroupRotate = true,
      .shaderSubgroupRotateClustered = true,
      .shaderFloatControls2 = true,
      .shaderExpectAssume = true,
      .rectangularLines = true,
      .bresenhamLines = true,
      .smoothLines = true,
      .stippledRectangularLines = false,
      .stippledBresenhamLines = true,
      .stippledSmoothLines = false,
      .vertexAttributeInstanceRateDivisor = true,
      .vertexAttributeInstanceRateZeroDivisor = true,
      .indexTypeUint8 = pdev->info.gfx_level >= GFX8,
      .dynamicRenderingLocalRead = true,
      .maintenance5 = true,
      .maintenance6 = true,

      /* The pipeline flags are ignored because it's not really possible to
       * control this at pipeline level.
       */
      .pipelineProtectedAccess = radv_tmz_enabled(pdev),
      .pipelineRobustness = true,
      .hostImageCopy = radv_host_image_copy_enabled(pdev),
      .pushDescriptor = true,

      /* VK_EXT_conditional_rendering */
      .conditionalRendering = true,
      .inheritedConditionalRendering = false,

      /* VK_KHR_vertex_attribute_divisor */
      .vertexAttributeInstanceRateDivisor = true,
      .vertexAttributeInstanceRateZeroDivisor = true,

      /* VK_EXT_transform_feedback */
      .transformFeedback = true,
      .geometryStreams = true,

      /* VK_EXT_memory_priority */
      .memoryPriority = true,

      /* VK_EXT_depth_clip_enable */
      .depthClipEnable = true,

      /* VK_NV_raw_access_chains */
      .shaderRawAccessChains = quasar_soc_is_supported_xclipse(pdev->info.xclipse_model),

      /* VK_KHR_compute_shader_derivatives */
      .computeDerivativeGroupQuads = true,
      .computeDerivativeGroupLinear = true,

      /* VK_EXT_ycbcr_image_arrays */
      .ycbcrImageArrays = true,

      /* VK_KHR_index_type_uint8 */
      .indexTypeUint8 = pdev->info.gfx_level >= GFX8,

      /* VK_KHR_pipeline_executable_properties */
      .pipelineExecutableInfo = true,

      /* VK_KHR_shader_clock */
      .shaderSubgroupClock = true,
      .shaderDeviceClock = pdev->info.gfx_level >= GFX8,

      /* VK_EXT_texel_buffer_alignment */
      .texelBufferAlignment = true,

      /* VK_AMD_device_coherent_memory */
      .deviceCoherentMemory = radv_device_coherent_memory_enabled(pdev),

      /* VK_KHR_line_rasterization */
      .rectangularLines = true,
      .bresenhamLines = true,
      .smoothLines = true,
      .stippledRectangularLines = false,
      .stippledBresenhamLines = true,
      .stippledSmoothLines = false,

      /* VK_KHR_robustness2 */
      .robustBufferAccess2 = true,
      .robustImageAccess2 = true,
      .nullDescriptor = true,

      /* VK_EXT_custom_border_color */
      .customBorderColors = true,
      .customBorderColorWithoutFormat = true,

      /* VK_EXT_extended_dynamic_state */
      .extendedDynamicState = true,

      /* VK_EXT_shader_atomic_float */
      .shaderBufferFloat32Atomics = true,
      .shaderBufferFloat32AtomicAdd = pdev->info.gfx_level >= GFX11 ||
                                     (pdev->info.xclipse_model == AC_XCLIPSE_940 && !pdev->use_llvm),
      .shaderBufferFloat64Atomics = true,
      .shaderBufferFloat64AtomicAdd = false,
      .shaderSharedFloat32Atomics = true,
      .shaderSharedFloat32AtomicAdd = pdev->info.gfx_level >= GFX8,
      .shaderSharedFloat64Atomics = true,
      .shaderSharedFloat64AtomicAdd = false,
      .shaderImageFloat32Atomics = true,
      .shaderImageFloat32AtomicAdd = pdev->info.gfx_level >= GFX12 && !pdev->use_llvm,
      .sparseImageFloat32Atomics = enable_sparse,
      .sparseImageFloat32AtomicAdd = enable_sparse && pdev->info.gfx_level >= GFX12 && !pdev->use_llvm,

      /* VK_EXT_4444_formats */
      .formatA4R4G4B4 = true,
      .formatA4B4G4R4 = true,

      /* VK_EXT_shader_image_atomic_int64 */
      .shaderImageInt64Atomics = true,
      .sparseImageInt64Atomics = enable_sparse,

      /* VK_EXT_mutable_descriptor_type */
      .mutableDescriptorType = true,

      /* VK_KHR_fragment_shading_rate */
      .pipelineFragmentShadingRate = true,
      .primitiveFragmentShadingRate = true,
      .attachmentFragmentShadingRate = radv_vrs_attachment_enabled(pdev),

      /* VK_KHR_workgroup_memory_explicit_layout */
      .workgroupMemoryExplicitLayout = true,
      .workgroupMemoryExplicitLayoutScalarBlockLayout = true,
      .workgroupMemoryExplicitLayout8BitAccess = true,
      .workgroupMemoryExplicitLayout16BitAccess = true,

      /* VK_EXT_provoking_vertex */
      .provokingVertexLast = true,
      .transformFeedbackPreservesProvokingVertex = true,

      /* VK_EXT_extended_dynamic_state2 */
      .extendedDynamicState2 = true,
      .extendedDynamicState2LogicOp = true,
      .extendedDynamicState2PatchControlPoints = true,

      /* VK_EXT_global_priority_query */
      .globalPriorityQuery = true,

      /* VK_KHR_acceleration_structure */
      .accelerationStructure = true,
      .accelerationStructureCaptureReplay = true,
      .accelerationStructureIndirectBuild = false,
      .accelerationStructureHostCommands = false,
      .descriptorBindingAccelerationStructureUpdateAfterBind = true,

      /* VK_EXT_buffer_device_address */
      .bufferDeviceAddressCaptureReplayEXT = false,

      /* VK_KHR_shader_subgroup_uniform_control_flow */
      .shaderSubgroupUniformControlFlow = true,

      /* VK_EXT_map_memory_placed */
      .memoryMapPlaced = pdev->info.xclipse_model != AC_XCLIPSE_530,
      .memoryMapRangePlaced = false,
      .memoryUnmapReserve = !pdev->info.is_virtio,

      /* VK_EXT_multi_draw */
      .multiDraw = true,

      /* VK_EXT_color_write_enable */
      .colorWriteEnable = true,

      /* VK_EXT_shader_atomic_float2 */
      .shaderBufferFloat16Atomics = false,
      .shaderBufferFloat16AtomicAdd = false,
      .shaderBufferFloat16AtomicMinMax = false,
      .shaderBufferFloat32AtomicMinMax = radv_has_shader_buffer_float_minmax(pdev, 32),
      .shaderBufferFloat64AtomicMinMax = radv_has_shader_buffer_float_minmax(pdev, 64),
      .shaderSharedFloat16Atomics = false,
      .shaderSharedFloat16AtomicAdd = false,
      .shaderSharedFloat16AtomicMinMax = false,
      .shaderSharedFloat32AtomicMinMax = true,
      .shaderSharedFloat64AtomicMinMax = true,
      .shaderImageFloat32AtomicMinMax = has_shader_image_float_minmax,
      .sparseImageFloat32AtomicMinMax = enable_sparse && has_shader_image_float_minmax,

#ifdef RADV_USE_WSI_PLATFORM
      /* VK_KHR_present_id */
      .presentId = true,

      /* VK_KHR_present_wait */
      .presentWait = pdev->vk.supported_extensions.KHR_present_wait,
#endif

      /* VK_EXT_primitive_topology_list_restart */
      .primitiveTopologyListRestart = true,
      .primitiveTopologyPatchListRestart = false,

      /* VK_KHR_ray_query */
      .rayQuery = true,

      /* VK_EXT_pipeline_library_group_handles */
      .pipelineLibraryGroupHandles = true,

      /* VK_KHR_ray_tracing_pipeline */
      .rayTracingPipeline = true,
      .rayTracingPipelineShaderGroupHandleCaptureReplay = true,
      .rayTracingPipelineShaderGroupHandleCaptureReplayMixed = false,
      .rayTracingPipelineTraceRaysIndirect = pdev->info.gfx_level >= GFX7,
      .rayTraversalPrimitiveCulling = true,

      /* VK_KHR_ray_tracing_maintenance1 */
      .rayTracingMaintenance1 = true,
      .rayTracingPipelineTraceRaysIndirect2 = radv_enable_rt(pdev) && pdev->info.gfx_level >= GFX7,

      /* VK_KHR_ray_tracing_position_fetch */
      .rayTracingPositionFetch = true,

      /* VK_EXT_vertex_input_dynamic_state */
      .vertexInputDynamicState = true,

      /* VK_EXT_image_view_min_lod */
      .minLod = true,

      /* VK_EXT_mesh_shader */
      .meshShader = taskmesh_en,
      .taskShader = radv_task_shader_enabled(pdev),
      .multiviewMeshShader = taskmesh_en,
      .primitiveFragmentShadingRateMeshShader = taskmesh_en,
      .meshShaderQueries = false,

      /* VK_EXT_depth_clip_control */
      .depthClipControl = true,

      /* VK_EXT_image_2d_view_of_3d  */
      .image2DViewOf3D = true,
      .sampler2DViewOf3D = (pdev->xclipse_texture_features & QUASAR_TEXTURE_2D_VIEW_OF_3D) != 0,

      /* VK_INTEL_shader_integer_functions2 */
      .shaderIntegerFunctions2 = true,

      /* VK_EXT_primitives_generated_query */
      .primitivesGeneratedQuery = true,
      .primitivesGeneratedQueryWithRasterizerDiscard = true,
      .primitivesGeneratedQueryWithNonZeroStreams = true,

      /* VK_EXT_non_seamless_cube_map */
      .nonSeamlessCubeMap = true,

      /* VK_EXT_border_color_swizzle */
      .borderColorSwizzle = true,
      .borderColorSwizzleFromImage = true,

      /* VK_EXT_shader_module_identifier */
      .shaderModuleIdentifier = true,

      /* VK_KHR_performance_query */
      .performanceCounterQueryPools = has_perf_query,
      .performanceCounterMultipleQueryPools = has_perf_query,

      /* VK_EXT_attachment_feedback_loop_layout */
      .attachmentFeedbackLoopLayout = true,

      /* VK_EXT_graphics_pipeline_library */
      .graphicsPipelineLibrary = true,

      /* VK_EXT_extended_dynamic_state3 */
      .extendedDynamicState3TessellationDomainOrigin = true,
      .extendedDynamicState3PolygonMode = true,
      .extendedDynamicState3SampleMask = true,
      .extendedDynamicState3AlphaToCoverageEnable = !pdev->use_llvm,
      .extendedDynamicState3LogicOpEnable = true,
      .extendedDynamicState3LineStippleEnable = true,
      .extendedDynamicState3ColorBlendEnable = !pdev->use_llvm,
      .extendedDynamicState3DepthClipEnable = true,
      .extendedDynamicState3ConservativeRasterizationMode = pdev->info.gfx_level >= GFX9,
      .extendedDynamicState3DepthClipNegativeOneToOne = true,
      .extendedDynamicState3ProvokingVertexMode = true,
      .extendedDynamicState3DepthClampEnable = true,
      .extendedDynamicState3ColorWriteMask = !pdev->use_llvm,
      .extendedDynamicState3RasterizationSamples = true,
      .extendedDynamicState3ColorBlendEquation = !pdev->use_llvm,
      .extendedDynamicState3SampleLocationsEnable = true,
      .extendedDynamicState3LineRasterizationMode = true,
      .extendedDynamicState3ExtraPrimitiveOverestimationSize = pdev->info.xclipse_model == AC_XCLIPSE_940,
      .extendedDynamicState3AlphaToOneEnable = !pdev->use_llvm,
      .extendedDynamicState3RasterizationStream = pdev->info.xclipse_model == AC_XCLIPSE_940,
      .extendedDynamicState3ColorBlendAdvanced = false,
      .extendedDynamicState3ViewportWScalingEnable = false,
      .extendedDynamicState3ViewportSwizzle = false,
      .extendedDynamicState3CoverageToColorEnable = false,
      .extendedDynamicState3CoverageToColorLocation = false,
      .extendedDynamicState3CoverageModulationMode = false,
      .extendedDynamicState3CoverageModulationTableEnable = false,
      .extendedDynamicState3CoverageModulationTable = false,
      .extendedDynamicState3CoverageReductionMode = false,
      .extendedDynamicState3RepresentativeFragmentTestEnable = false,
      .extendedDynamicState3ShadingRateImageEnable = false,

      /* VK_EXT_descriptor_buffer */
      .descriptorBuffer = true,
      .descriptorBufferCaptureReplay = true,
      .descriptorBufferImageLayoutIgnored = true,
      .descriptorBufferPushDescriptors = true,

      /* VK_AMD_shader_early_and_late_fragment_tests */
      .shaderEarlyAndLateFragmentTestsAMD = true,

      /* VK_EXT_image_sliced_view_of_3d */
      .imageSlicedViewOf3D = true,

#ifdef RADV_USE_WSI_PLATFORM
      /* VK_KHR_swapchain_maintenance1 */
      .swapchainMaintenance1 = true,
#endif

      /* VK_EXT_attachment_feedback_loop_dynamic_state */
      .attachmentFeedbackLoopDynamicState = true,

      /* VK_EXT_dynamic_rendering_unused_attachments */
      .dynamicRenderingUnusedAttachments = true,

      /* VK_KHR_fragment_shader_barycentric */
      .fragmentShaderBarycentric = true,

      /* VK_EXT_depth_bias_control */
      .depthBiasControl = true,
      .leastRepresentableValueForceUnormRepresentation = true,
      .floatRepresentation = true,
      .depthBiasExact = true,

      /* VK_EXT_fragment_shader_interlock */
      .fragmentShaderSampleInterlock = has_fragment_shader_interlock,
      .fragmentShaderPixelInterlock = has_fragment_shader_interlock,
      .fragmentShaderShadingRateInterlock = false,

      /* VK_EXT_pipeline_robustness */
      .pipelineRobustness = true,

      /* VK_KHR_maintenance5 */
      .maintenance5 = true,

      /* VK_KHR_cooperative_matrix */
      .cooperativeMatrix = radv_cooperative_matrix_enabled(pdev),
      .cooperativeMatrixRobustBufferAccess = false,

      /* VK_EXT_cooperative_matrix_maintenance1 */
      .cooperativeMatrixProperties2 = true,
      .cooperativeMatrixReductions = pdev->info.xclipse_model != AC_XCLIPSE_940,
      .cooperativeMatrixConversions = pdev->info.xclipse_model != AC_XCLIPSE_940,
      .cooperativeMatrixPerElementOperations = pdev->info.xclipse_model != AC_XCLIPSE_940,
      .cooperativeMatrixGetCoordinate = pdev->info.xclipse_model != AC_XCLIPSE_940,

      /* VK_EXT_image_compression_control */
      .imageCompressionControl = radv_compression_control_enabled(pdev),

#ifdef RADV_USE_WSI_PLATFORM
      /* VK_EXT_image_compression_control_swapchain */
      .imageCompressionControlSwapchain = radv_compression_control_enabled(pdev),
#endif

      /* VK_EXT_device_fault */
      .deviceFaultEXT = true,
      .deviceFaultVendorBinaryEXT = RADV_DEBUG(instance, HANG),

      /* VK_KHR_depth_clamp_zero_one */
      .depthClampZeroOne = true,

      /* VK_KHR_maintenance6 */
      .maintenance6 = true,

      /* VK_KHR_shader_subgroup_rotate */
      .shaderSubgroupRotate = true,
      .shaderSubgroupRotateClustered = true,

      /* VK_EXT_shader_object */
      .shaderObject = true,

      /* VK_KHR_shader_expect_assume */
      .shaderExpectAssume = true,

      /* VK_KHR_shader_maximal_reconvergence */
      .shaderMaximalReconvergence = true,

      /* VK_KHR_shader_quad_control */
      .shaderQuadControl = true,

      /* VK_EXT_address_binding_report */
      .reportAddressBinding = true,

      /* VK_EXT_nested_command_buffer */
      .nestedCommandBuffer = true,
      .nestedCommandBufferRendering = true,
      .nestedCommandBufferSimultaneousUse = true,

      /* VK_KHR_dynamic_rendering_local_read */
      .dynamicRenderingLocalRead = true,

      /* VK_EXT_legacy_vertex_attributes */
      .legacyVertexAttributes = true,

      /* VK_MESA_image_alignment_control */
      .imageAlignmentControl = true,

      /* VK_EXT_shader_replicated_composites */
      .shaderReplicatedComposites = true,

      /* VK_KHR_maintenance7 */
      .maintenance7 = true,

      /* VK_KHR_video_maintenance1 */
      .videoMaintenance1 = true,

      /* VK_KHR_video_maintenance2 */
      .videoMaintenance2 = true,

      /* VK_KHR_pipeline_binary */
      .pipelineBinaries = true,

      /* VK_KHR_shader_relaxed_extended_instruction */
      .shaderRelaxedExtendedInstruction = true,

      /* VK_KHR_shader_float_controls2 */
      .shaderFloatControls2 = true,

      /* VK_EXT_depth_clamp_control */
      .depthClampControl = true,

      /* VK_EXT_device_generated_commands */
      .deviceGeneratedCommands = true,
      .dynamicGeneratedPipelineLayout = true,

      /* VK_KHR_maintenance8 */
      .maintenance8 = true,

      /* VK_EXT_device_memory_report */
      .deviceMemoryReport = true,

      /* VK_KHR_shader_bfloat16 */
      .shaderBFloat16Type = true,
      .shaderBFloat16DotProduct = pdev->info.gfx_level >= GFX12,
      .shaderBFloat16CooperativeMatrix = radv_cooperative_matrix_enabled(pdev),

      /* VK_EXT_zero_initialize_device_memory */
      .zeroInitializeDeviceMemory = true,

      /* VK_KHR_video_decode_vp9 */
      .videoDecodeVP9 = true,

      /* VK_KHR_maintenance9 */
      .maintenance9 = true,

      /* VK_KHR_unified_layouts */
      .unifiedImageLayouts = true,
      .unifiedImageLayoutsVideo = pdev->info.xclipse_model != AC_XCLIPSE_940,

      /* VK_EXT_shader_float8 */
      .shaderFloat8 = true,
      .shaderFloat8CooperativeMatrix = radv_cooperative_matrix_enabled(pdev),

      /* VK_NV_cooperative_matrix2 */
      .cooperativeMatrixConversionsNV = true,
      .cooperativeMatrixFlexibleDimensions = true,
      .cooperativeMatrixReductionsNV = true,
      .cooperativeMatrixPerElementOperationsNV = true,
      .cooperativeMatrixTensorAddressing = true,
      .cooperativeMatrixBlockLoads = true,

      /* VK_NV_cooperative_matrix_decode_vector */
      .cooperativeMatrixDecodeVector = true,

      /* VK_KHR_video_encode_av1 */
      .videoEncodeAV1 = true,

#ifdef RADV_USE_WSI_PLATFORM
      /* VK_KHR_present_id2 */
      .presentId2 = true,

      /* VK_KHR_present_wait2 */
      .presentWait2 = true,
#endif

      /* VK_KHR_video_encode_feedback2 */
      .videoEncodeFeedback2 = true,

      /* VK_KHR_video_encode_intra_refresh */
      .videoEncodeIntraRefresh = true,

      /* VK_KHR_video_encode_quantization_map */
      .videoEncodeQuantizationMap = true,

      /* VK_KHR_shader_untyped_pointers */
      .shaderUntypedPointers = true,

      /* VK_EXT_ycbcr_2plane_444_formats */
      .ycbcr2plane444Formats = true,

      /* VK_EXT_shader_uniform_buffer_unsized_array */
      .shaderUniformBufferUnsizedArray = true,

      /* VK_KHR_maintenance10 */
      .maintenance10 = true,

      /* VK_VALVE_video_encode_rgb_conversion */
      .videoEncodeRgbConversion = true,

      /* VK_EXT_custom_resolve */
      .customResolve = true,

      /* VK_EXT_multisampled_render_to_single_sampled */
      .multisampledRenderToSingleSampled = radv_msrtss_enabled(pdev),

#ifdef RADV_USE_WSI_PLATFORM
      /* VK_EXT_present_timing */
      /* The actual query is deferred to surface time. */
      .presentTiming = true,
      .presentAtAbsoluteTime = true,
      .presentAtRelativeTime = true,
#endif

      /* VK_KHR_internally_synchronized_queues */
      .internallySynchronizedQueues = true,

      /* VK_VALVE_shader_mixed_float_dot_product */
      .shaderMixedFloatDotProductFloat16AccFloat32 = true,
      .shaderMixedFloatDotProductFloat16AccFloat16 = pdev->info.gfx_level >= GFX11,
      .shaderMixedFloatDotProductBFloat16Acc = radv_bfloat16_enabled(pdev),
      .shaderMixedFloatDotProductFloat8AccFloat32 = pdev->info.gfx_level >= GFX11_7,

      /* VK_KHR_copy_memory_indirect */
      .indirectMemoryCopy = pdev->info.gfx_level >= GFX8,
      .indirectMemoryToImageCopy = pdev->info.gfx_level >= GFX8,

      /* VK_KHR_device_address_commands */
      .deviceAddressCommands = true,

      /* VK_EXT_primitive_restart_index */
      .primitiveRestartIndex = true,

      /* VK_EXT_descriptor_heap */
      .descriptorHeap = true,
      .descriptorHeapCaptureReplay = true,

      /* VK_KHR_shader_constant_data */
      .shaderConstantData = true,

      /* VK_KHR_maintenance11 */
      .maintenance11 = true,

      /* VK_KHR_shader_fma */
      .shaderFmaFloat16 = radv_shader_fp16_enabled(pdev),
      .shaderFmaFloat32 = true,
      .shaderFmaFloat64 = true,

      /* VK_KHR_device_fault */
      .deviceFault = true,
      .deviceFaultVendorBinary = RADV_DEBUG(instance, HANG),
      .deviceFaultReportMasked = true,
      .deviceFaultDeviceLostOnMasked = false,

      /* VK_KHR_shader_abort */
      .shaderAbort = radv_shader_abort_enabled(pdev),

      /* VK_EXT_shader_split_barrier */
      .shaderSplitBarrier = radv_split_barrier_enabled(pdev),

      /* VK_KHR_extended_flags */
      .extendedFlags = true,
      .indirectCopy = quasar_soc_is_supported_xclipse(pdev->info.xclipse_model) && pdev->info.gfx_level >= GFX8,
      .bufferDeviceAddressAllocationAlignment = quasar_soc_is_supported_xclipse(pdev->info.xclipse_model),
      .descriptorSetHostMapping = quasar_soc_is_supported_xclipse(pdev->info.xclipse_model),
      .descriptorPoolOverallocation = quasar_soc_is_supported_xclipse(pdev->info.xclipse_model),

      /* VK_AMD_anti_lag */
      .antiLag = true,

      /* VK_KHR_maintenance12 */
      .maintenance12 = true,

      /* VK_EXT_vertex_address_binding_unrestricted */
      .vertexAddressBindingUnrestricted = true,

      /* VK_EXT_shader_early_and_late_fragment_tests */
      .shaderEarlyAndLateFragmentTests = true,

      /* VK_EXT_external_semaphore_drm_syncobj */
      .externalSemaphoreDrmSyncobj = true,

      /* VK_EXT_image_tiling_control */
      .imageTilingControl = true,
   };
}

static size_t
radv_max_descriptor_set_size()
{
   /* make sure that the entire descriptor set is addressable with a signed
    * 32-bit int. So the sum of all limits scaled by descriptor size has to
    * be at most 2 GiB. the combined image & samples object count as one of
    * both. This limit is for the pipeline layout, not for the set layout, but
    * there is no set limit, so we just set a pipeline limit. I don't think
    * any app is going to hit this soon. */
   return ((1ull << 31) - 16 * MAX_DYNAMIC_BUFFERS - MAX_INLINE_UNIFORM_BLOCK_SIZE * MAX_INLINE_UNIFORM_BLOCK_COUNT) /
          (32 /* uniform buffer, 32 due to potential space wasted on alignment */ +
           32 /* storage buffer, 32 due to potential space wasted on alignment */ +
           32 /* sampler, largest when combined with image */ + 64 /* sampled image */ + 64 /* storage image */);
}

static uint32_t
radv_uniform_buffer_offset_alignment(const struct radv_physical_device *pdev)
{
   uint32_t uniform_offset_alignment = pdev->drirc.debug.override_uniform_offset_alignment;
   if (!util_is_power_of_two_or_zero(uniform_offset_alignment)) {
      fprintf(stderr,
              "ERROR: invalid radv_override_uniform_offset_alignment setting %d:"
              "not a power of two\n",
              uniform_offset_alignment);
      uniform_offset_alignment = 0;
   }

   /* Take at least the hardware limit. */
   return MAX2(uniform_offset_alignment, 4);
}

static const char *
radv_get_compiler_string(struct radv_physical_device *pdev)
{
   if (!pdev->use_llvm) {
      /* Some games like SotTR apply shader workarounds if the LLVM
       * version is too old or if the LLVM version string is
       * missing. This gives 2-5% performance with SotTR and ACO.
       */
      if (pdev->drirc.performance.report_llvm9_version_string) {
         return " (LLVM 9.0.1)";
      }

      return "";
   }

#if RADV_LLVM_BACKEND
   return " (LLVM " MESA_LLVM_VERSION_STRING ")";
#else
   UNREACHABLE("LLVM is not available");
#endif
}

static void
radv_init_image_properties(struct radv_physical_device *pdev)
{
   uint32_t width, height, depth;

   if (pdev->info.gfx_level >= GFX12) {
      /* GFX12 supports 64K but it's not reported because this would prevent 16-bit texture compiler
       * optimizations.
       */
      width = 32768;
      height = 32768;
      depth = 16384;
   } else if (pdev->info.gfx_level >= GFX10) {
      width = 16384;
      height = 16384;
      depth = 8192;
   } else {
      width = 16384;
      height = 16384;
      depth = 2048;
   }

   pdev->image_props.max_dims.width = width;
   pdev->image_props.max_dims.height = height;
   pdev->image_props.max_dims.depth = depth;
   pdev->image_props.max_array_layers = pdev->info.gfx_level >= GFX10 ? 8192 : 2048;
}

static void
radv_get_physical_device_properties(struct radv_physical_device *pdev)
{
   /* Xclipse GFX11 shader cores support 1/2/4 samples; 8x resolves incorrectly. */
   VkSampleCountFlags sample_counts = pdev->info.gfx11_shader_core ? 0x7 : 0xf;

   size_t max_descriptor_set_size = radv_max_descriptor_set_size();

   const bool discrete = pdev->info.has_dedicated_vram &&
                         !quasar_soc_is_supported_xclipse(pdev->info.xclipse_model);
   const VkPhysicalDeviceType device_type = discrete ? VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU :
                                                      VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU;

   const bool has_fp16 = radv_shader_fp16_enabled(pdev);
   const bool enable_sparse = radv_sparse_enabled(pdev);

   VkShaderStageFlags taskmesh_stages =
      (radv_taskmesh_enabled(pdev) ? VK_SHADER_STAGE_MESH_BIT_EXT : 0) |
      (radv_task_shader_enabled(pdev) ? VK_SHADER_STAGE_TASK_BIT_EXT : 0);
   VkShaderStageFlags rt_stages = radv_enable_rt(pdev) ? RADV_RT_STAGE_BITS : 0;

   bool accel_dot = pdev->info.compiler_info.has_accelerated_dot_product;
   bool gfx11plus = pdev->info.gfx_level >= GFX11;
   /* 0036: dot-product properties follow the shader ISA (GFX11 on Xclipse), see get_nir_options_for_stage. */
   bool gfx11_dot = gfx11plus || pdev->info.gfx11_shader_core;

   VkExtent2D vrs_texel_extent = radv_vrs_attachment_enabled(pdev) ? (VkExtent2D){8, 8} : (VkExtent2D){0, 0};
   const int32_t max_viewport_size = pdev->info.gfx_level >= GFX12 ? 32768 : 16384;

   uint64_t os_page_size = 4096;
   os_get_page_size(&os_page_size);

   radv_init_image_properties(pdev);

   VkQueueFlags copy_memory_indirect_queues = 0;
   if (radv_graphics_queue_enabled(pdev))
      copy_memory_indirect_queues |= VK_QUEUE_GRAPHICS_BIT;
   if (radv_compute_queue_enabled(pdev))
      copy_memory_indirect_queues |= VK_QUEUE_COMPUTE_BIT;

   pdev->vk.properties = (struct vk_properties){
#if DETECT_OS_ANDROID && ANDROID_API_LEVEL >= 33
      .sharedImage = pdev->info.xclipse_model == AC_XCLIPSE_940 &&
                     debug_get_bool_option("RADV_XCLIPSE_SHARED_PRESENT", true) &&
                     vk_android_get_front_buffer_usage() != 0,
#endif
      .quasarAbiVersion = radv_quasar_extensions_enabled(pdev) ? 1 : 0,
      .quasarMaxSessions = 16,
      .quasarMaxFramesPerSession = 64,
      .quasarMaxSessionThreads = 8,
      .quasarMaxWorkDurationNs = 2000000000ull,
      .quasarSupportedTelemetryMask = VK_QUASAR_TELEMETRY_POLICY_BIT | VK_QUASAR_TELEMETRY_COUNTERS_BIT |
                                      VK_QUASAR_TELEMETRY_WORK_REPORT_BIT | VK_QUASAR_TELEMETRY_THERMAL_STATUS_BIT,
      .quasarDirectFrequencyControl = false,
      .quasarPresentationControl = false,
      .quasarTimeDomain = VK_TIME_DOMAIN_CLOCK_MONOTONIC_KHR,
      .underlyingAPI = VK_LAYERED_DRIVER_UNDERLYING_API_NONE_MSFT,
#ifdef MESA_ANDROID_STRICT
      .apiVersion = RADV_API_VERSION,
#else
      .apiVersion = pdev->info.gfx_level >= GFX8 ? RADV_API_VERSION : RADV_API_VERSION_1_3,
#endif
      .driverVersion = vk_get_driver_version(),
      .vendorID = ATI_VENDOR_ID,
      .deviceID = pdev->info.pci_id,
      .deviceType = device_type,
      .maxImageDimension1D = pdev->image_props.max_dims.width,
      .maxImageDimension2D = MIN2(pdev->image_props.max_dims.width, pdev->image_props.max_dims.height),
      .maxImageDimension3D =
         MIN3(pdev->image_props.max_dims.width, pdev->image_props.max_dims.height, pdev->image_props.max_dims.depth),
      .maxImageDimensionCube = MIN2(pdev->image_props.max_dims.width, pdev->image_props.max_dims.height),
      .maxImageArrayLayers = pdev->image_props.max_array_layers,
      .maxTexelBufferElements = 512 * 1024 * 1024,
      .maxUniformBufferRange = UINT32_MAX,
      .maxStorageBufferRange = UINT32_MAX,
      .maxPushConstantsSize = MAX_PUSH_CONSTANTS_SIZE,
      .maxMemoryAllocationCount = UINT32_MAX,
      .maxSamplerAllocationCount = 64 * 1024,
      .bufferImageGranularity = 1,
      .sparseAddressSpaceSize = enable_sparse ? pdev->info.sparse_va_size : 0,
      .maxBoundDescriptorSets = MAX_SETS,
      .maxPerStageDescriptorSamplers = max_descriptor_set_size,
      .maxPerStageDescriptorUniformBuffers = max_descriptor_set_size,
      .maxPerStageDescriptorStorageBuffers = max_descriptor_set_size,
      .maxPerStageDescriptorSampledImages = max_descriptor_set_size,
      .maxPerStageDescriptorStorageImages = max_descriptor_set_size,
      .maxPerStageDescriptorInputAttachments = max_descriptor_set_size,
      .maxPerStageResources = max_descriptor_set_size,
      .maxDescriptorSetSamplers = max_descriptor_set_size,
      .maxDescriptorSetUniformBuffers = max_descriptor_set_size,
      .maxDescriptorSetUniformBuffersDynamic = MAX_DYNAMIC_UNIFORM_BUFFERS,
      .maxDescriptorSetStorageBuffers = max_descriptor_set_size,
      .maxDescriptorSetStorageBuffersDynamic = MAX_DYNAMIC_STORAGE_BUFFERS,
      .maxDescriptorSetSampledImages = max_descriptor_set_size,
      .maxDescriptorSetStorageImages = max_descriptor_set_size,
      .maxDescriptorSetInputAttachments = max_descriptor_set_size,
      .maxVertexInputAttributes = MAX_VERTEX_ATTRIBS,
      .maxVertexInputBindings = MAX_VBS,
      .maxVertexInputAttributeOffset = UINT32_MAX,
      .maxVertexInputBindingStride = 2048,
      .maxVertexOutputComponents = 128,
      .maxTessellationGenerationLevel = 64,
      .maxTessellationPatchSize = 32,
      .maxTessellationControlPerVertexInputComponents = 128,
      .maxTessellationControlPerVertexOutputComponents = 128,
      .maxTessellationControlPerPatchOutputComponents = 120,
      .maxTessellationControlTotalOutputComponents = 4096,
      .maxTessellationEvaluationInputComponents = 128,
      .maxTessellationEvaluationOutputComponents = 128,
      .maxGeometryShaderInvocations = 32,
      .maxGeometryInputComponents = 64,
      .maxGeometryOutputComponents = 128,
      .maxGeometryOutputVertices = 256,
      .maxGeometryTotalOutputComponents = 1024,
      .maxFragmentInputComponents = 128,
      .maxFragmentOutputAttachments = 8,
      .maxFragmentDualSrcAttachments = 1,
      .maxFragmentCombinedOutputResources = max_descriptor_set_size,
      /* This assumes that we always execute compute shaders in CU mode. */
      .maxComputeSharedMemorySize = ac_get_max_lds_size_per_wg(pdev->info.gfx_level, MESA_SHADER_COMPUTE, false),
      .maxComputeWorkGroupCount = {4294967295, 65535, 65535},
      .maxComputeWorkGroupInvocations = 1024,
      .maxComputeWorkGroupSize = {1024, 1024, 1024},
      .subPixelPrecisionBits = 8,
      .subTexelPrecisionBits = 8,
      .mipmapPrecisionBits = 8,
      .maxDrawIndexedIndexValue = UINT32_MAX,
      .maxDrawIndirectCount = UINT32_MAX,
      .maxSamplerLodBias = 16,
      .maxSamplerAnisotropy = 16,
      .maxViewports = MAX_VIEWPORTS,
      .maxViewportDimensions = {max_viewport_size, max_viewport_size},
      .viewportBoundsRange = {-2 * max_viewport_size, 2 * max_viewport_size - 1},
      .viewportSubPixelBits = 8,
      .minMemoryMapAlignment = 4096, /* A page */
      .minTexelBufferOffsetAlignment = 4,
      .minUniformBufferOffsetAlignment = radv_uniform_buffer_offset_alignment(pdev),
      .minStorageBufferOffsetAlignment = 4,
      .minTexelOffset = -32,
      .maxTexelOffset = 31,
      .minTexelGatherOffset = -32,
      .maxTexelGatherOffset = 31,
      .minInterpolationOffset = -2,
      .maxInterpolationOffset = 2,
      .subPixelInterpolationOffsetBits = 8,
      .maxFramebufferWidth = MAX_FRAMEBUFFER_WIDTH,
      .maxFramebufferHeight = MAX_FRAMEBUFFER_HEIGHT,
      .maxFramebufferLayers = (1 << 10),
      .framebufferColorSampleCounts = sample_counts,
      .framebufferDepthSampleCounts = sample_counts,
      .framebufferStencilSampleCounts = sample_counts,
      .framebufferNoAttachmentsSampleCounts = sample_counts,
      .maxColorAttachments = MAX_RTS,
      .sampledImageColorSampleCounts = sample_counts,
      .sampledImageIntegerSampleCounts = sample_counts,
      .sampledImageDepthSampleCounts = sample_counts,
      .sampledImageStencilSampleCounts = sample_counts,
      .storageImageSampleCounts = sample_counts,
      .maxSampleMaskWords = 1,
      .timestampComputeAndGraphics = true,
      .timestampPeriod = 1000000.0 / pdev->info.clock_crystal_freq,
      .maxClipDistances = 8,
      .maxCullDistances = 8,
      .maxCombinedClipAndCullDistances = 8,
      .discreteQueuePriorities = 2,
      .pointSizeRange = {0.0, 8191.875},
      .lineWidthRange = {0.0, 8.0},
      .pointSizeGranularity = (1.0 / 8.0),
      .lineWidthGranularity = (1.0 / 8.0),
      .strictLines = false, /* FINISHME */
      .standardSampleLocations = true,
      .optimalBufferCopyOffsetAlignment = 1,
      .optimalBufferCopyRowPitchAlignment = 1,
      .nonCoherentAtomSize = 64,
      .sparseResidencyNonResidentStrict = enable_sparse,
      .sparseResidencyAlignedMipSize = enable_sparse && !pdev->info.has_sparse_unaligned_mip_size,
      .sparseResidencyStandard2DBlockShape = enable_sparse,
      .sparseResidencyStandard3DBlockShape = enable_sparse && pdev->info.has_sparse_image_standard_3d,

      /* Vulkan 1.1 */
      .driverID = VK_DRIVER_ID_MESA_RADV,
      .deviceLUIDValid = false, /* The LUID is for Windows. */
      .deviceNodeMask = 0,
      .subgroupSize = RADV_SUBGROUP_SIZE,
      .subgroupSupportedStages =
         VK_SHADER_STAGE_ALL_GRAPHICS | VK_SHADER_STAGE_COMPUTE_BIT | taskmesh_stages | rt_stages,
      .subgroupSupportedOperations = VK_SUBGROUP_FEATURE_BASIC_BIT | VK_SUBGROUP_FEATURE_VOTE_BIT |
                                     VK_SUBGROUP_FEATURE_ARITHMETIC_BIT | VK_SUBGROUP_FEATURE_BALLOT_BIT |
                                     VK_SUBGROUP_FEATURE_CLUSTERED_BIT | VK_SUBGROUP_FEATURE_QUAD_BIT |
                                     VK_SUBGROUP_FEATURE_SHUFFLE_BIT | VK_SUBGROUP_FEATURE_SHUFFLE_RELATIVE_BIT |
                                     VK_SUBGROUP_FEATURE_ROTATE_BIT | VK_SUBGROUP_FEATURE_ROTATE_CLUSTERED_BIT |
                                     (quasar_soc_is_supported_xclipse(pdev->info.xclipse_model) ? VK_SUBGROUP_FEATURE_PARTITIONED_BIT_NV
                                                                                 : 0),
      .subgroupQuadOperationsInAllStages = true,
      .pointClippingBehavior = VK_POINT_CLIPPING_BEHAVIOR_ALL_CLIP_PLANES,
      .maxMultiviewViewCount = AC_MULTIVIEW_MAX_VIEWS,
      .maxMultiviewInstanceIndex = INT_MAX,
      .protectedNoFault = false,
      .maxPerSetDescriptors = RADV_MAX_PER_SET_DESCRIPTORS,
      .maxMemoryAllocationSize = radv_max_bo_size(pdev),
      .maxBufferDeviceAddressAllocationAlignment = pdev->info.xclipse_model == AC_XCLIPSE_940 ? 65536 : 0,

      /* Vulkan 1.2 */
      /* On AMD hardware, denormals and rounding modes for fp16/fp64 are
       * controlled by the same config register.
       */
      .denormBehaviorIndependence =
         has_fp16 ? VK_SHADER_FLOAT_CONTROLS_INDEPENDENCE_32_BIT_ONLY : VK_SHADER_FLOAT_CONTROLS_INDEPENDENCE_ALL,
      .roundingModeIndependence =
         has_fp16 ? VK_SHADER_FLOAT_CONTROLS_INDEPENDENCE_32_BIT_ONLY : VK_SHADER_FLOAT_CONTROLS_INDEPENDENCE_ALL,
      /* With LLVM, do not allow both preserving and flushing denorms because
       * different shaders in the same pipeline can have different settings and
       * this won't work for merged shaders. To make it work, this requires LLVM
       * support for changing the register. The same logic applies for the
       * rounding modes because they are configured with the same config
       * register.
       */
      .shaderDenormFlushToZeroFloat32 = true,
      .shaderDenormPreserveFloat32 = !pdev->use_llvm,
      .shaderRoundingModeRTEFloat32 = true,
      .shaderRoundingModeRTZFloat32 = !pdev->use_llvm,
      .shaderSignedZeroInfNanPreserveFloat32 = true,
      .shaderDenormFlushToZeroFloat16 = has_fp16 && !pdev->use_llvm,
      .shaderDenormPreserveFloat16 = has_fp16,
      .shaderRoundingModeRTEFloat16 = has_fp16,
      .shaderRoundingModeRTZFloat16 = has_fp16 && !pdev->use_llvm,
      .shaderSignedZeroInfNanPreserveFloat16 = has_fp16,
      .shaderDenormFlushToZeroFloat64 = !pdev->use_llvm &&
         (!quasar_soc_is_supported_xclipse(pdev->info.xclipse_model) || !quasar_soft_fp64_enabled()),
      .shaderDenormPreserveFloat64 = true,
      .shaderRoundingModeRTEFloat64 = true,
      .shaderRoundingModeRTZFloat64 = !pdev->use_llvm &&
         (!quasar_soc_is_supported_xclipse(pdev->info.xclipse_model) || !quasar_soft_fp64_enabled()),
      .shaderSignedZeroInfNanPreserveFloat64 = true,
      .maxUpdateAfterBindDescriptorsInAllPools = UINT32_MAX / 64,
      .shaderUniformBufferArrayNonUniformIndexingNative = false,
      .shaderSampledImageArrayNonUniformIndexingNative = false,
      .shaderStorageBufferArrayNonUniformIndexingNative = false,
      .shaderStorageImageArrayNonUniformIndexingNative = false,
      .shaderInputAttachmentArrayNonUniformIndexingNative = false,
      .robustBufferAccessUpdateAfterBind = true,
      .quadDivergentImplicitLod = false,
      .maxPerStageDescriptorUpdateAfterBindSamplers = max_descriptor_set_size,
      .maxPerStageDescriptorUpdateAfterBindUniformBuffers = max_descriptor_set_size,
      .maxPerStageDescriptorUpdateAfterBindStorageBuffers = max_descriptor_set_size,
      .maxPerStageDescriptorUpdateAfterBindSampledImages = max_descriptor_set_size,
      .maxPerStageDescriptorUpdateAfterBindStorageImages = max_descriptor_set_size,
      .maxPerStageDescriptorUpdateAfterBindInputAttachments = max_descriptor_set_size,
      .maxPerStageUpdateAfterBindResources = max_descriptor_set_size,
      .maxDescriptorSetUpdateAfterBindSamplers = max_descriptor_set_size,
      .maxDescriptorSetUpdateAfterBindUniformBuffers = max_descriptor_set_size,
      .maxDescriptorSetUpdateAfterBindUniformBuffersDynamic = MAX_DYNAMIC_UNIFORM_BUFFERS,
      .maxDescriptorSetUpdateAfterBindStorageBuffers = max_descriptor_set_size,
      .maxDescriptorSetUpdateAfterBindStorageBuffersDynamic = MAX_DYNAMIC_STORAGE_BUFFERS,
      .maxDescriptorSetUpdateAfterBindSampledImages = max_descriptor_set_size,
      .maxDescriptorSetUpdateAfterBindStorageImages = max_descriptor_set_size,
      .maxDescriptorSetUpdateAfterBindInputAttachments = max_descriptor_set_size,
      /* We support all of the depth resolve modes */
      .supportedDepthResolveModes = VK_RESOLVE_MODE_SAMPLE_ZERO_BIT | VK_RESOLVE_MODE_AVERAGE_BIT |
                                    VK_RESOLVE_MODE_MIN_BIT | VK_RESOLVE_MODE_MAX_BIT | VK_RESOLVE_MODE_CUSTOM_BIT_EXT,
      /* Average doesn't make sense for stencil so we don't support that */
      .supportedStencilResolveModes = VK_RESOLVE_MODE_SAMPLE_ZERO_BIT | VK_RESOLVE_MODE_MIN_BIT |
                                      VK_RESOLVE_MODE_MAX_BIT | VK_RESOLVE_MODE_CUSTOM_BIT_EXT,
      .independentResolveNone = true,
      .independentResolve = true,
      /* GFX6-8 only support single channel min/max filter. */
      .filterMinmaxImageComponentMapping = pdev->info.gfx_level >= GFX9,
      .filterMinmaxSingleComponentFormats = true,
      .maxTimelineSemaphoreValueDifference = UINT64_MAX,
      .framebufferIntegerColorSampleCounts = sample_counts,

      /* Vulkan 1.3 */
      .minSubgroupSize = pdev->info.gfx_level >= GFX10 ? 32 : 64,
      .maxSubgroupSize = 64,
      .maxComputeWorkgroupSubgroups = UINT32_MAX,
      .requiredSubgroupSizeStages = pdev->info.gfx_level >= GFX10
                                       ? VK_SHADER_STAGE_COMPUTE_BIT | VK_SHADER_STAGE_FRAGMENT_BIT | taskmesh_stages
                                       : 0,
      .maxInlineUniformBlockSize = MAX_INLINE_UNIFORM_BLOCK_SIZE,
      .maxPerStageDescriptorInlineUniformBlocks = MAX_INLINE_UNIFORM_BLOCK_SIZE * MAX_SETS,
      .maxPerStageDescriptorUpdateAfterBindInlineUniformBlocks = MAX_INLINE_UNIFORM_BLOCK_SIZE * MAX_SETS,
      .maxDescriptorSetInlineUniformBlocks = MAX_INLINE_UNIFORM_BLOCK_COUNT,
      .maxDescriptorSetUpdateAfterBindInlineUniformBlocks = MAX_INLINE_UNIFORM_BLOCK_COUNT,
      .maxInlineUniformTotalSize = UINT16_MAX,
      .integerDotProduct8BitUnsignedAccelerated = accel_dot,
      .integerDotProduct8BitSignedAccelerated = accel_dot,
      .integerDotProduct8BitMixedSignednessAccelerated = accel_dot && gfx11_dot,
      .integerDotProduct4x8BitPackedUnsignedAccelerated = accel_dot,
      .integerDotProduct4x8BitPackedSignedAccelerated = accel_dot,
      .integerDotProduct4x8BitPackedMixedSignednessAccelerated = accel_dot && gfx11_dot,
      .integerDotProduct16BitUnsignedAccelerated = accel_dot && !gfx11_dot,
      .integerDotProduct16BitSignedAccelerated = accel_dot && !gfx11_dot,
      .integerDotProduct16BitMixedSignednessAccelerated = false,
      .integerDotProduct32BitUnsignedAccelerated = false,
      .integerDotProduct32BitSignedAccelerated = false,
      .integerDotProduct32BitMixedSignednessAccelerated = false,
      .integerDotProduct64BitUnsignedAccelerated = false,
      .integerDotProduct64BitSignedAccelerated = false,
      .integerDotProduct64BitMixedSignednessAccelerated = false,
      .integerDotProductAccumulatingSaturating8BitUnsignedAccelerated = accel_dot,
      .integerDotProductAccumulatingSaturating8BitSignedAccelerated = accel_dot,
      .integerDotProductAccumulatingSaturating8BitMixedSignednessAccelerated = accel_dot && gfx11_dot,
      .integerDotProductAccumulatingSaturating4x8BitPackedUnsignedAccelerated = accel_dot,
      .integerDotProductAccumulatingSaturating4x8BitPackedSignedAccelerated = accel_dot,
      .integerDotProductAccumulatingSaturating4x8BitPackedMixedSignednessAccelerated = accel_dot && gfx11_dot,
      .integerDotProductAccumulatingSaturating16BitUnsignedAccelerated = accel_dot && !gfx11_dot,
      .integerDotProductAccumulatingSaturating16BitSignedAccelerated = accel_dot && !gfx11_dot,
      .integerDotProductAccumulatingSaturating16BitMixedSignednessAccelerated = false,
      .integerDotProductAccumulatingSaturating32BitUnsignedAccelerated = false,
      .integerDotProductAccumulatingSaturating32BitSignedAccelerated = false,
      .integerDotProductAccumulatingSaturating32BitMixedSignednessAccelerated = false,
      .integerDotProductAccumulatingSaturating64BitUnsignedAccelerated = false,
      .integerDotProductAccumulatingSaturating64BitSignedAccelerated = false,
      .integerDotProductAccumulatingSaturating64BitMixedSignednessAccelerated = false,
      .storageTexelBufferOffsetAlignmentBytes = 4,
      .storageTexelBufferOffsetSingleTexelAlignment = true,
      .uniformTexelBufferOffsetAlignmentBytes = 4,
      .uniformTexelBufferOffsetSingleTexelAlignment = true,
      .maxBufferSize = radv_max_bo_size(pdev),

      /* Vulkan 1.4 */
      .lineSubPixelPrecisionBits = 4,
      .maxVertexAttribDivisor = UINT32_MAX,
      .supportsNonZeroFirstInstance = true,
      .maxPushDescriptors = MAX_PUSH_DESCRIPTORS,
      .dynamicRenderingLocalReadDepthStencilAttachments = true,
      .dynamicRenderingLocalReadMultisampledAttachments = true,
      .earlyFragmentMultisampleCoverageAfterSampleCounting = true,
      .earlyFragmentSampleMaskTestBeforeSampleCounting = true,
      .depthStencilSwizzleOneSupport = true,
      .polygonModePointSize = true,
      .nonStrictSinglePixelWideLinesUseParallelogram = true,
      .nonStrictWideLinesUseParallelogram = true,
      .blockTexelViewCompatibleMultipleLayers = true,
      .maxCombinedImageSamplerDescriptorCount = 3,
      .fragmentShadingRateClampCombinerInputs = true,
      .defaultRobustnessStorageBuffers = VK_PIPELINE_ROBUSTNESS_BUFFER_BEHAVIOR_ROBUST_BUFFER_ACCESS,
      .defaultRobustnessUniformBuffers = VK_PIPELINE_ROBUSTNESS_BUFFER_BEHAVIOR_ROBUST_BUFFER_ACCESS,
      .defaultRobustnessVertexInputs = VK_PIPELINE_ROBUSTNESS_BUFFER_BEHAVIOR_DISABLED,
      .defaultRobustnessImages = VK_PIPELINE_ROBUSTNESS_IMAGE_BEHAVIOR_ROBUST_IMAGE_ACCESS_2,

      /* VK_EXT_discard_rectangles */
      .maxDiscardRectangles = MAX_DISCARD_RECTANGLES,

      /* VK_EXT_external_memory_host */
      .minImportedHostPointerAlignment = 4096,

      /* VK_AMD_shader_core_properties */
      /* Shader engines. */
      .shaderEngineCount = pdev->info.max_se,
      .shaderArraysPerEngineCount = pdev->info.max_sa_per_se,
      .computeUnitsPerShaderArray = pdev->info.min_good_cu_per_sa,
      .simdPerComputeUnit = pdev->info.compiler_info.num_simd_per_compute_unit,
      .wavefrontsPerSimd = pdev->info.compiler_info.max_waves_per_simd,
      .wavefrontSize = 64,

      /* SGPR. */
      .sgprsPerSimd = pdev->info.compiler_info.num_physical_sgprs_per_simd,
      .minSgprAllocation = pdev->info.compiler_info.min_sgpr_alloc,
      .maxSgprAllocation = pdev->info.compiler_info.max_sgpr_alloc,
      .sgprAllocationGranularity = pdev->info.compiler_info.sgpr_alloc_granularity,

      /* VGPR. */
      .vgprsPerSimd = pdev->info.compiler_info.num_physical_wave64_vgprs_per_simd,
      .minVgprAllocation = pdev->info.compiler_info.min_wave64_vgpr_alloc,
      .maxVgprAllocation = pdev->info.compiler_info.max_vgpr_alloc,
      .vgprAllocationGranularity = pdev->info.compiler_info.wave64_vgpr_alloc_granularity,

      /* VK_AMD_shader_core_properties2 */
      .shaderCoreFeatures = 0,
      .activeComputeUnitCount = pdev->info.num_cu,

      /* VK_EXT_conservative_rasterization */
      .primitiveOverestimationSize = 0,
      .maxExtraPrimitiveOverestimationSize = 0,
      .extraPrimitiveOverestimationSizeGranularity = 0,
      .primitiveUnderestimation = true,
      .conservativePointAndLineRasterization = false,
      .degenerateTrianglesRasterized = true,
      .degenerateLinesRasterized = false,
      .fullyCoveredFragmentShaderInputVariable = true,
      .conservativeRasterizationPostDepthCoverage =
         pdev->info.gfx_level >= GFX10 &&
         /* The combination of VRS + underestimate conservative rasterization + post depth coverage
          * seem to not behave correctly on few RDNA2 GPUs. It might be similar to
          * has_vrs_ds_export_bug but this isn't documented anywhere. Be conservative here.
          */
         pdev->info.family != CHIP_NAVI21 && pdev->info.family != CHIP_NAVI22 && pdev->info.family != CHIP_VANGOGH,

#ifndef _WIN32
      /* VK_EXT_pci_bus_info */
      .pciDomain = pdev->bus_info.domain,
      .pciBus = pdev->bus_info.bus,
      .pciDevice = pdev->bus_info.dev,
      .pciFunction = pdev->bus_info.func,
#endif

      /* VK_EXT_transform_feedback */
      .maxTransformFeedbackStreams = MAX_SO_STREAMS,
      .maxTransformFeedbackBuffers = MAX_SO_BUFFERS,
      .maxTransformFeedbackBufferSize = UINT32_MAX,
      .maxTransformFeedbackStreamDataSize = 512,
      .maxTransformFeedbackBufferDataSize = 512,
      .maxTransformFeedbackBufferDataStride = 512,
      .transformFeedbackQueries = true,
      .transformFeedbackStreamsLinesTriangles = true,
      .transformFeedbackRasterizationStreamSelect = false,
      .transformFeedbackDraw = true,

      /* VK_EXT_sample_locations */
      .sampleLocationSampleCounts = (pdev->info.gfx_level >= GFX10 ? VK_SAMPLE_COUNT_1_BIT : 0) |
                                    VK_SAMPLE_COUNT_2_BIT | VK_SAMPLE_COUNT_4_BIT |
                                    (pdev->info.gfx11_shader_core ? 0 : VK_SAMPLE_COUNT_8_BIT),
      .maxSampleLocationGridSize = (VkExtent2D){2, 2},
      .sampleLocationCoordinateRange = {0.0f, 0.9375f},
      .sampleLocationSubPixelBits = 4,
      .variableSampleLocations = true,

      /* VK_KHR_robustness2 */
      .robustStorageBufferAccessSizeAlignment = 4,
      .robustUniformBufferAccessSizeAlignment = 4,

      /* VK_EXT_custom_border_color */
      .maxCustomBorderColorSamplers = RADV_BORDER_COLOR_COUNT,

      /* VK_KHR_fragment_shading_rate */
      .minFragmentShadingRateAttachmentTexelSize = vrs_texel_extent,
      .maxFragmentShadingRateAttachmentTexelSize = vrs_texel_extent,
      .maxFragmentShadingRateAttachmentTexelSizeAspectRatio = 1,
      .primitiveFragmentShadingRateWithMultipleViewports = true,
      .layeredShadingRateAttachments = false,
      .fragmentShadingRateNonTrivialCombinerOps = true,
      .maxFragmentSize = (VkExtent2D){2, 2},
      .maxFragmentSizeAspectRatio = 2,
      .maxFragmentShadingRateCoverageSamples = 16,
      .maxFragmentShadingRateRasterizationSamples = VK_SAMPLE_COUNT_4_BIT,
      .fragmentShadingRateWithShaderDepthStencilWrites = !pdev->info.has_vrs_ds_export_bug,
      .fragmentShadingRateWithSampleMask = true,
      .fragmentShadingRateWithShaderSampleMask = !pdev->info.compiler_info.has_vrs_ds_export_bug,
      .fragmentShadingRateWithConservativeRasterization = true,
      .fragmentShadingRateWithFragmentShaderInterlock = pdev->info.gfx_level >= GFX11 && radv_has_pops(pdev),
      .fragmentShadingRateWithCustomSampleLocations = true,
      .fragmentShadingRateStrictMultiplyCombiner = true,

      /* VK_EXT_provoking_vertex */
      .provokingVertexModePerPipeline = true,
      .transformFeedbackPreservesTriangleFanProvokingVertex = true,

      /* VK_KHR_acceleration_structure */
      .maxGeometryCount = (1 << 24) - 1,
      .maxInstanceCount = (1 << 24) - 1,
      .maxPrimitiveCount = (1 << 29) - 1,
      .maxPerStageDescriptorAccelerationStructures = max_descriptor_set_size,
      .maxPerStageDescriptorUpdateAfterBindAccelerationStructures = max_descriptor_set_size,
      .maxDescriptorSetAccelerationStructures = max_descriptor_set_size,
      .maxDescriptorSetUpdateAfterBindAccelerationStructures = max_descriptor_set_size,
      /* Technically we can work with 128-byte alignment, but DOOM: The Dark Ages breaks if
       * the alignment is lower than this.
       */
      .minAccelerationStructureScratchOffsetAlignment = 256,

      /* VK_EXT_multi_draw */
      .maxMultiDrawCount = 2048,

      /* VK_KHR_ray_tracing_pipeline */
      .shaderGroupHandleSize = RADV_RT_HANDLE_SIZE,
      .maxRayRecursionDepth = 31,    /* Minimum allowed for DXR. */
      .maxShaderGroupStride = 16384, /* dummy */
      /* This isn't strictly necessary, but Doom Eternal breaks if the
       * alignment is any lower. */
      .shaderGroupBaseAlignment = RADV_RT_HANDLE_SIZE,
      .shaderGroupHandleCaptureReplaySize = sizeof(struct radv_rt_capture_replay_handle),
      .maxRayDispatchInvocationCount = 1 << 30, /* Required limit. */
      .shaderGroupHandleAlignment = 16,
      .maxRayHitAttributeSize = RADV_MAX_HIT_ATTRIB_SIZE,

      /* VK_KHR_performance_query */
      .allowCommandBufferQueryCopies = false,

      /* VK_EXT_graphics_pipeline_library */
      .graphicsPipelineLibraryFastLinking = true,
      .graphicsPipelineLibraryIndependentInterpolationDecoration = true,

      /* VK_EXT_mesh_shader */
      .maxTaskWorkGroupTotalCount = 4194304, /* 2^22 min required */
      .maxTaskWorkGroupCount = {65535, 65535, 65535},
      .maxTaskWorkGroupInvocations = 1024,
      .maxTaskWorkGroupSize = {1024, 1024, 1024},
      .maxTaskPayloadSize = 16384, /* 16K min required */
      .maxTaskSharedMemorySize = 65536,
      .maxTaskPayloadAndSharedMemorySize = 65536,

      .maxMeshWorkGroupTotalCount = 4194304, /* 2^22 min required */
      .maxMeshWorkGroupCount = {65535, 65535, 65535},
      .maxMeshWorkGroupInvocations = 256, /* Max NGG HW limit */
      .maxMeshWorkGroupSize = {256, 256, 256},
      .maxMeshOutputMemorySize = 32 * 1024,                   /* 32K min required */
      .maxMeshSharedMemorySize = 28672,                       /* 28K min required */
      .maxMeshPayloadAndSharedMemorySize = 16384 + 28672,     /* 28K min required */
      .maxMeshPayloadAndOutputMemorySize = 16384 + 32 * 1024, /* 47K min required */
      .maxMeshOutputComponents = 128,                         /* 32x vec4 min required */
      .maxMeshOutputVertices = 256,
      .maxMeshOutputPrimitives = 256,
      .maxMeshOutputLayers = 8,
      .maxMeshMultiviewViewCount = AC_MULTIVIEW_MAX_VIEWS,
      .meshOutputPerVertexGranularity = 1,
      .meshOutputPerPrimitiveGranularity = 1,

      .maxPreferredTaskWorkGroupInvocations = 64,
      .maxPreferredMeshWorkGroupInvocations = 128,
      .prefersLocalInvocationVertexOutput = true,
      .prefersLocalInvocationPrimitiveOutput = true,
      .prefersCompactVertexOutput = true,
      .prefersCompactPrimitiveOutput = false,

      /* VK_EXT_extended_dynamic_state3 */
      .dynamicPrimitiveTopologyUnrestricted = false,

      /* VK_EXT_descriptor_buffer */
      .combinedImageSamplerDescriptorSingleArray = true,
      .bufferlessPushDescriptors = true,
      .allowSamplerImageViewPostSubmitCreation = false,
      .descriptorBufferOffsetAlignment = 4,
      .maxDescriptorBufferBindings = MAX_SETS,
      .maxResourceDescriptorBufferBindings = MAX_SETS,
      .maxSamplerDescriptorBufferBindings = MAX_SETS,
      .maxEmbeddedImmutableSamplerBindings = MAX_SETS,
      .maxEmbeddedImmutableSamplers = radv_max_descriptor_set_size(),
      /* No data required for capture/replay (except for sparse buffers/images) but these values
       * need to be non-zero.
       */
      .bufferCaptureReplayDescriptorDataSize = 8,
      .imageCaptureReplayDescriptorDataSize = 8,
      .imageViewCaptureReplayDescriptorDataSize = 1,
      .samplerCaptureReplayDescriptorDataSize = 4,
      .accelerationStructureCaptureReplayDescriptorDataSize = 1,
      .EDBsamplerDescriptorSize = RADV_SAMPLER_DESC_SIZE,
      .combinedImageSamplerDescriptorSize = radv_get_combined_image_sampler_desc_size(pdev),
      .sampledImageDescriptorSize = radv_get_sampled_image_desc_size(pdev),
      .storageImageDescriptorSize = RADV_STORAGE_IMAGE_DESC_SIZE,
      .uniformTexelBufferDescriptorSize = radv_get_texel_buffer_desc_size(pdev),
      .robustUniformTexelBufferDescriptorSize = radv_get_texel_buffer_desc_size(pdev),
      .storageTexelBufferDescriptorSize = radv_get_texel_buffer_desc_size(pdev),
      .robustStorageTexelBufferDescriptorSize = radv_get_texel_buffer_desc_size(pdev),
      .uniformBufferDescriptorSize = RADV_BUFFER_DESC_SIZE,
      .robustUniformBufferDescriptorSize = RADV_BUFFER_DESC_SIZE,
      .storageBufferDescriptorSize = RADV_BUFFER_DESC_SIZE,
      .robustStorageBufferDescriptorSize = RADV_BUFFER_DESC_SIZE,
      .inputAttachmentDescriptorSize = radv_get_sampled_image_desc_size(pdev),
      .accelerationStructureDescriptorSize = RADV_ACCEL_STRUCT_DESC_SIZE,
      .maxSamplerDescriptorBufferRange = UINT32_MAX,
      .maxResourceDescriptorBufferRange = UINT32_MAX,
      .samplerDescriptorBufferAddressSpaceSize = RADV_MAX_MEMORY_ALLOCATION_SIZE,
      .resourceDescriptorBufferAddressSpaceSize = RADV_MAX_MEMORY_ALLOCATION_SIZE,
      .descriptorBufferAddressSpaceSize = RADV_MAX_MEMORY_ALLOCATION_SIZE,

      /* VK_KHR_fragment_shader_barycentric */
      .triStripVertexOrderIndependentOfProvokingVertex = false,

      /* VK_EXT_pipeline_robustness */
      .defaultRobustnessStorageBuffers = VK_PIPELINE_ROBUSTNESS_BUFFER_BEHAVIOR_ROBUST_BUFFER_ACCESS,
      .defaultRobustnessUniformBuffers = VK_PIPELINE_ROBUSTNESS_BUFFER_BEHAVIOR_ROBUST_BUFFER_ACCESS,
      .defaultRobustnessVertexInputs = VK_PIPELINE_ROBUSTNESS_BUFFER_BEHAVIOR_DISABLED,
      .defaultRobustnessImages = VK_PIPELINE_ROBUSTNESS_IMAGE_BEHAVIOR_ROBUST_IMAGE_ACCESS_2,

      /* VK_KHR_cooperative_matrix */
      .cooperativeMatrixSupportedStages = VK_SHADER_STAGE_COMPUTE_BIT,

      /* VK_EXT_map_memory_placed */
      .minPlacedMemoryMapAlignment = os_page_size,

      /* VK_EXT_nested_command_buffer */
      .maxCommandBufferNestingLevel = UINT32_MAX,

      /* VK_EXT_legacy_vertex_attributes */
      .nativeUnalignedPerformance = false,

      /* VK_MESA_image_alignment_control */
      .supportedImageAlignmentMask = (4 * 1024) | (64 * 1024) | (gfx11plus ? 256 * 1024 : 0),

      /* VK_KHR_maintenance7 */
      .robustFragmentShadingRateAttachmentAccess = true,
      .separateDepthStencilAttachmentAccess = true,
      .maxDescriptorSetTotalUniformBuffersDynamic = MAX_DYNAMIC_UNIFORM_BUFFERS,
      .maxDescriptorSetTotalStorageBuffersDynamic = MAX_DYNAMIC_STORAGE_BUFFERS,
      .maxDescriptorSetTotalBuffersDynamic = MAX_DYNAMIC_BUFFERS,
      .maxDescriptorSetUpdateAfterBindTotalUniformBuffersDynamic = MAX_DYNAMIC_UNIFORM_BUFFERS,
      .maxDescriptorSetUpdateAfterBindTotalStorageBuffersDynamic = MAX_DYNAMIC_STORAGE_BUFFERS,
      .maxDescriptorSetUpdateAfterBindTotalBuffersDynamic = MAX_DYNAMIC_BUFFERS,

      /* VK_KHR_pipeline_binary */
      .pipelineBinaryInternalCache = true,
      .pipelineBinaryInternalCacheControl = true,
      .pipelineBinaryPrefersInternalCache = false,
      .pipelineBinaryPrecompiledInternalCache = false,
      .pipelineBinaryCompressedData = false,

      /* VK_KHR_compute_shader_derivatives */
      .meshAndTaskShaderDerivatives = radv_task_shader_enabled(pdev),

      /* VK_EXT_device_generated_commands */
      .maxIndirectPipelineCount = 4096,
      .maxIndirectShaderObjectCount = 4096,
      .maxIndirectSequenceCount = 1048576,
      .maxIndirectCommandsTokenCount = 128,
      .maxIndirectCommandsTokenOffset = 2047,
      .maxIndirectCommandsIndirectStride = 2048,
      .supportedIndirectCommandsInputModes = VK_INDIRECT_COMMANDS_INPUT_MODE_VULKAN_INDEX_BUFFER_EXT |
                                             VK_INDIRECT_COMMANDS_INPUT_MODE_DXGI_INDEX_BUFFER_EXT,
      .supportedIndirectCommandsShaderStages =
         VK_SHADER_STAGE_ALL_GRAPHICS | VK_SHADER_STAGE_COMPUTE_BIT |
         (pdev->info.has_taskmesh_indirect0_bug || pdev->xclipse_taskmesh_emul ? 0 : taskmesh_stages) | rt_stages,
      .supportedIndirectCommandsShaderStagesPipelineBinding = VK_SHADER_STAGE_COMPUTE_BIT,
      .supportedIndirectCommandsShaderStagesShaderBinding = VK_SHADER_STAGE_COMPUTE_BIT,
      .deviceGeneratedCommandsTransformFeedback = true,
      .deviceGeneratedCommandsMultiDrawIndirectCount = true,

      /* VK_KHR_maintenance9 */
      .image2DViewOf3DSparse = enable_sparse && pdev->info.has_sparse_image_3d,
      .defaultVertexAttributeValue = VK_DEFAULT_VERTEX_ATTRIBUTE_VALUE_ZERO_ZERO_ZERO_ZERO_KHR,

      /* VK_NV_cooperative_matrix2 */
      .cooperativeMatrixFlexibleDimensionsMaxDimension = 1024,

      /* VK_KHR_maintenance10 */
      .rgba4OpaqueBlackSwizzled = true,
      .resolveSrgbFormatAppliesTransferFunction = true,
      .resolveSrgbFormatSupportsTransferFunctionControl = true,

      /* VK_KHR_copy_memory_indirect */
      .supportedQueues = copy_memory_indirect_queues,

      /* VK_EXT_descriptor_heap */
      .samplerHeapAlignment = 4,
      .resourceHeapAlignment = 4,
      .maxSamplerHeapSize = ~0,
      .maxResourceHeapSize = ~0,
      .minSamplerHeapReservedRange = 0,
      .minSamplerHeapReservedRangeWithEmbedded = 0,
      .minResourceHeapReservedRange = 0,
      .samplerDescriptorSize = RADV_SAMPLER_DESC_SIZE,
      .imageDescriptorSize = radv_get_sampled_image_desc_size(pdev),
      .bufferDescriptorSize = RADV_BUFFER_DESC_SIZE,
      .samplerDescriptorAlignment = 4,
      .imageDescriptorAlignment = 4,
      .bufferDescriptorAlignment = 4,
      .maxPushDataSize = MAX_PUSH_CONSTANTS_SIZE,
      .imageCaptureReplayOpaqueDataSize = 8,
      .maxDescriptorHeapEmbeddedSamplers = 2048,
      .samplerYcbcrConversionCount = 3,
      .sparseDescriptorHeaps = false,
      .protectedDescriptorHeaps = radv_tmz_enabled(pdev),

      /* VK_KHR_device_fault */
      .maxDeviceFaultCount = 1,

      /* VK_KHR_shader_abort */
      .maxShaderAbortMessageSize = RADV_MAX_SHADER_ABORT_MESSAGE_SIZE,

      /* VK_EXT_shader_split_barrier */
      .splitBarrierReservedSharedMemory = 0,

      /* VK_KHR_maintenance12 */
      .maxInputAttachmentIndex = ~0,
   };

   struct vk_properties *p = &pdev->vk.properties;

   if (strlen(pdev->drirc.debug.force_vk_devicename) > 0) {
      snprintf(p->deviceName, sizeof(p->deviceName), "%s", pdev->drirc.debug.force_vk_devicename);
   } else {
      strcpy(p->deviceName, pdev->marketing_name);
   }
   memcpy(p->pipelineCacheUUID, pdev->cache_uuid, VK_UUID_SIZE);

   memcpy(p->deviceUUID, pdev->device_uuid, VK_UUID_SIZE);
   memcpy(p->driverUUID, pdev->driver_uuid, VK_UUID_SIZE);
   memset(p->deviceLUID, 0, VK_LUID_SIZE);

   /* Xclipse 940 under the Winlator Wrapper reports the Samsung ID; see radv_xclipse_driver_id(). */
   p->driverID = radv_xclipse_driver_id(pdev);
   snprintf(p->driverName, VK_MAX_DRIVER_NAME_SIZE, "%s",
            quasar_soc_is_supported_xclipse(pdev->info.xclipse_model) ? "Quasar" : "radv");
   snprintf(p->driverInfo, VK_MAX_DRIVER_INFO_SIZE, "Mesa " PACKAGE_VERSION MESA_GIT_SHA1 "%s",
            radv_get_compiler_string(pdev));

   p->conformanceVersion = (VkConformanceVersion){
      .major = 1,
      .minor = 4,
      .subminor = 5,
      .patch = 3,
   };

   /* VK_EXT_host_image_copy */
   static const VkImageLayout supported_layouts[] = {
      VK_IMAGE_LAYOUT_UNDEFINED,
      VK_IMAGE_LAYOUT_GENERAL,
      VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
      VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL,
      VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL,
      VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
      VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
      VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
      VK_IMAGE_LAYOUT_PREINITIALIZED,
      VK_IMAGE_LAYOUT_DEPTH_READ_ONLY_STENCIL_ATTACHMENT_OPTIMAL,
      VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_STENCIL_READ_ONLY_OPTIMAL,
      VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL,
      VK_IMAGE_LAYOUT_DEPTH_READ_ONLY_OPTIMAL,
      VK_IMAGE_LAYOUT_STENCIL_ATTACHMENT_OPTIMAL,
      VK_IMAGE_LAYOUT_STENCIL_READ_ONLY_OPTIMAL,
      VK_IMAGE_LAYOUT_READ_ONLY_OPTIMAL,
      VK_IMAGE_LAYOUT_ATTACHMENT_OPTIMAL,
      VK_IMAGE_LAYOUT_RENDERING_LOCAL_READ,
      VK_IMAGE_LAYOUT_PRESENT_SRC_KHR,
      VK_IMAGE_LAYOUT_VIDEO_DECODE_DST_KHR,
      VK_IMAGE_LAYOUT_VIDEO_DECODE_SRC_KHR,
      VK_IMAGE_LAYOUT_VIDEO_DECODE_DPB_KHR,
      VK_IMAGE_LAYOUT_FRAGMENT_SHADING_RATE_ATTACHMENT_OPTIMAL_KHR,
      VK_IMAGE_LAYOUT_VIDEO_ENCODE_DST_KHR,
      VK_IMAGE_LAYOUT_VIDEO_ENCODE_SRC_KHR,
      VK_IMAGE_LAYOUT_VIDEO_ENCODE_DPB_KHR,
      VK_IMAGE_LAYOUT_ATTACHMENT_FEEDBACK_LOOP_OPTIMAL_EXT,
      VK_IMAGE_LAYOUT_ZERO_INITIALIZED_EXT,
      VK_IMAGE_LAYOUT_VIDEO_ENCODE_QUANTIZATION_MAP_KHR,
   };

   p->revisionId = pdev->info.pci_rev_id;
   p->maxSqttSeBufferSize = 0;
   p->perfBlockCount = 0;
   p->pPerfBlocks = NULL;

   p->copySrcLayoutCount = ARRAY_SIZE(supported_layouts);
   p->pCopySrcLayouts = (VkImageLayout *)supported_layouts;
   p->copyDstLayoutCount = ARRAY_SIZE(supported_layouts);
   p->pCopyDstLayouts = (VkImageLayout *)supported_layouts;
   memcpy(p->optimalTilingLayoutUUID, pdev->optimal_tiling_layout_uuid, VK_UUID_SIZE);
   p->identicalMemoryTypeRequirements = false;

   /* VK_EXT_physical_device_drm */
#ifndef _WIN32
   if (pdev->available_nodes & (1 << DRM_NODE_PRIMARY)) {
      p->drmHasPrimary = true;
      p->drmPrimaryMajor = (int64_t)major(pdev->primary_devid);
      p->drmPrimaryMinor = (int64_t)minor(pdev->primary_devid);
   } else {
      p->drmHasPrimary = false;
   }
   if (pdev->available_nodes & (1 << DRM_NODE_RENDER)) {
      p->drmHasRender = true;
      p->drmRenderMajor = (int64_t)major(pdev->render_devid);
      p->drmRenderMinor = (int64_t)minor(pdev->render_devid);
   } else {
      p->drmHasRender = false;
   }
#endif

   /* VK_EXT_shader_module_identifier */
   STATIC_ASSERT(sizeof(vk_shaderModuleIdentifierAlgorithmUUID) == sizeof(p->shaderModuleIdentifierAlgorithmUUID));
   memcpy(p->shaderModuleIdentifierAlgorithmUUID, vk_shaderModuleIdentifierAlgorithmUUID,
          sizeof(p->shaderModuleIdentifierAlgorithmUUID));

   /* VK_EXT_shader_object */
   radv_device_get_cache_uuid(pdev, p->shaderBinaryUUID);
   p->shaderBinaryVersion = 1;
}




static bool
radv_is_gpu_supported(const struct radeon_info *info)
{
   /* AMD CDNA isn't supported. */
   if (info->gfx_level == GFX9 && !info->has_graphics)
      return false;

   /* Unknown GPU generations aren't supported. */
   if (info->gfx_level > GFX12)
      return false;

   return true;
}

void
radv_xclipse_memory_trace_log(const struct radv_physical_device *pdev, const char *fmt, ...)
{
#if DETECT_OS_ANDROID
   char line[512];
   va_list args;
   va_start(args, fmt);
   const int length = vsnprintf(line, sizeof(line), fmt, args);
   va_end(args);
   if (length < 0 || length >= sizeof(line))
      return;
   ssize_t written;
   do {
      written = write(pdev->xclipse_memory_trace_fd, line, length);
   } while (written < 0 && errno == EINTR);
   if (written != length)
      QUASAR_DIAG(6, "RADV_MEM", "memory trace write incomplete; census invalid");
#else
   (void)pdev;
   (void)fmt;
#endif
}

void
radv_physical_device_destroy(struct vk_physical_device *vk_device)
{
   struct radv_physical_device *pdev = container_of(vk_device, struct radv_physical_device, vk);
   const struct radv_instance *instance = radv_physical_device_instance(pdev);

   driDestroyOptionCache(&pdev->drirc.options);
   driDestroyOptionInfo(&pdev->drirc.available_options);

   radv_finish_wsi(pdev);
   ac_destroy_perfcounters(&pdev->ac_perfcounters);
   free(pdev->perfcounters);
   if (pdev->addrlib)
      ac_addrlib_destroy(pdev->addrlib);
   disk_cache_destroy(pdev->vk.disk_cache);
   disk_cache_destroy(pdev->disk_cache_meta);
   if (pdev->wsi_master_fd != -1)
      close(pdev->wsi_master_fd);
   if (pdev->wsi_syncobj_fd != -1)
      close(pdev->wsi_syncobj_fd);
#if DETECT_OS_ANDROID
   if (pdev->xclipse_memory_trace)
      close(pdev->xclipse_memory_trace_fd);
#endif
   simple_mtx_destroy(&pdev->drm_device_mtx);
#ifndef _WIN32
   if (pdev->drm_device)
      ac_drm_device_deinitialize(pdev->drm_device);
#endif
   vk_physical_device_finish(&pdev->vk);
   vk_free(&instance->vk.alloc, pdev);
}

// clang-format off
static const uint32_t driconf_device_versions[] = {
   [GFX6] = 60,
   [GFX7] = 70,
   [GFX8] = 80,
   [GFX9] = 90,
   [GFX10] = 100,
   [GFX10_3] = 103,
   [GFX11] = 110,
   [GFX11_5] = 115,
   [GFX11_7] = 117,
   [GFX12] = 120,
   [GFX12_1] = 121,
   [GFX13] = 130,
};
// clang-format on

static uint32_t
radv_get_driconf_device_version(const struct radv_physical_device *pdev)
{
   assert(pdev->info.gfx_level < ARRAY_SIZE(driconf_device_versions));
   uint32_t device_version = driconf_device_versions[pdev->info.gfx_level];
   assert(device_version != 0 && "Unknown gfx_level for the driconf device version");
   return device_version;
}

static void
radv_init_dri_options(struct radv_physical_device *pdev)
{
   const struct radv_instance *instance = radv_physical_device_instance(pdev);
   const uint32_t device_version = radv_get_driconf_device_version(pdev);
   struct radv_drirc *drirc = &pdev->drirc;

   radv_parse_dri_options(drirc, &(driConfigFileParseParams){
                                    .driverName = "radv",
                                    .deviceVersion = device_version,
                                    .applicationName = instance->vk.app_info.app_name,
                                    .applicationVersion = instance->vk.app_info.app_version,
                                    .engineName = instance->vk.app_info.engine_name,
                                    .engineVersion = instance->vk.app_info.engine_version,
                                 });

   if (instance->vk.app_info.engine_name && !strcmp(instance->vk.app_info.engine_name, "DXVK")) {
      /* Since 2.3.1+, DXVK uses the application version to notify the driver about D3D9. */
      const bool is_d3d9 = instance->vk.app_info.app_version & 0x1;

      drirc->debug.disable_trunc_coord &= !is_d3d9;
   }
}




static const char *
radv_xclipse_display_name(enum quasar_soc model)
{
   switch (model) {
   case AC_XCLIPSE_940: return "MAGELLAN";
   case AC_XCLIPSE_540: return "ARIEL";
   case AC_XCLIPSE_920: return "VOYAGER";
   case AC_XCLIPSE_530: return "TITAN";
   case AC_XCLIPSE_550: return "TRITON";
   case AC_XCLIPSE_950: return "GALILEO";
   case AC_XCLIPSE_960: return "JUNO";
   default: return NULL;
   }
}

static const char *
radv_xclipse_model_number(enum quasar_soc model)
{
   switch (model) {
   case AC_XCLIPSE_940: return "940";
   case AC_XCLIPSE_540: return "540";
   case AC_XCLIPSE_920: return "920";
   case AC_XCLIPSE_530: return "530";
   case AC_XCLIPSE_550: return "550";
   case AC_XCLIPSE_950: return "950";
   case AC_XCLIPSE_960: return "960";
   default: return NULL;
   }
}

static VkResult
radv_physical_device_try_create(struct radv_instance *instance, drmDevicePtr drm_device,
                                struct radv_physical_device **pdev_out)
{
#ifdef _WIN32
   assert(drm_device == NULL);
   return VK_ERROR_INCOMPATIBLE_DRIVER;
#else
   VkResult result;
   int fd = -1;
   const char *path = drm_device->nodes[DRM_NODE_RENDER];
   enum radv_drm_device_type drm_device_type;
   drmVersionPtr version;

   fd = open(path, O_RDWR | O_CLOEXEC);
   if (fd < 0) {
      return vk_errorf(instance, VK_ERROR_INCOMPATIBLE_DRIVER, "Could not open device %s: %m", path);
   }

   version = drmGetVersion(fd);
   if (!version) {
      close(fd);

      return vk_errorf(instance, VK_ERROR_INCOMPATIBLE_DRIVER,
                       "Could not get the kernel driver version for device %s: %m", path);
   }

   if (!strcmp(version->name, "amdgpu")) {
      drm_device_type = RADV_DRM_DEVICE_AMDGPU;
#ifdef HAVE_AMDGPU_VIRTIO
      if (debug_get_bool_option("AMD_FORCE_VPIPE", false)) {
         drm_device_type = RADV_DRM_DEVICE_AMDGPU_VPIPE;
         close(fd);
         fd = -1;
      }
#endif
   } else
#ifdef HAVE_AMDGPU_VIRTIO
      if (!strcmp(version->name, "virtio_gpu")) {
      drm_device_type = RADV_DRM_DEVICE_VIRTIO;
   } else
#endif
   {
      drmFreeVersion(version);
      close(fd);

      return vk_errorf(instance, VK_ERROR_INCOMPATIBLE_DRIVER, "Device '%s' is not using the AMDGPU kernel driver: %m",
                       path);
   }
   drmFreeVersion(version);

   if (RADV_DEBUG(instance, STARTUP))
      fprintf(stderr, "radv: info: Found device '%s'.\n", path);

   struct radv_physical_device *pdev =
      vk_zalloc2(&instance->vk.alloc, NULL, sizeof(*pdev), 8, VK_SYSTEM_ALLOCATION_SCOPE_INSTANCE);
   if (!pdev) {
      result = vk_error(instance, VK_ERROR_OUT_OF_HOST_MEMORY);
      goto fail_fd;
   }

   pdev->wsi_master_fd = -1;
   pdev->wsi_syncobj_fd = -1;

   simple_mtx_init(&pdev->drm_device_mtx, mtx_plain);

   struct vk_physical_device_dispatch_table dispatch_table;
   vk_physical_device_dispatch_table_from_entrypoints(&dispatch_table, &radv_physical_device_entrypoints, true);
   vk_physical_device_dispatch_table_from_entrypoints(&dispatch_table, &wsi_physical_device_entrypoints, false);

   result = vk_physical_device_init(&pdev->vk, &instance->vk, NULL, NULL, NULL, &dispatch_table);
   if (result != VK_SUCCESS) {
      goto fail;
   }

   pdev->drm_device_type = drm_device_type;

   const bool is_virtio =
      pdev->drm_device_type == RADV_DRM_DEVICE_AMDGPU_VPIPE || pdev->drm_device_type == RADV_DRM_DEVICE_VIRTIO;

   struct radeon_winsys_info winsys_info;

   result =
      radv_amdgpu_winsys_query_info(fd, is_virtio, !RADV_DEBUG(instance, NO_CACHE_COMPAT), &winsys_info);
   if (result != VK_SUCCESS) {
      result = vk_errorf(instance, result, "failed to query GPU info");
      goto fail;
   }

   memcpy(&pdev->info, &winsys_info.base, sizeof(pdev->info));
   const unsigned zpp_limit = quasar_cached_u32("QUASAR_ZPP_MAX_VERTICES", 10, 0);
   pdev->quasar_zpp_limit = quasar_zpp_resolve_limit(pdev->info.xclipse_model, zpp_limit);
   pdev->use_quasar_xclipse_binner = quasar_xclipse_vendor_binner_enabled(
      pdev->info.xclipse_model,
      quasar_cached_integer("RADV_XCLIPSE_PBB", "debug.radv_xclipse_pbb", 10, 0) == 1);
   pdev->quasar_xclipse_vrs_rate = quasar_xclipse_vrs_rate(
      pdev->info.xclipse_model,
      quasar_cached_integer("RADV_XCLIPSE_VRS", "debug.radv_xclipse_vrs", 10, 0));
   if (pdev->info.xclipse_model != AC_XCLIPSE_940 && !pdev->use_quasar_xclipse_binner)
      pdev->quasar_zpp_limit = 0;
#if DETECT_OS_ANDROID
   if (pdev->info.xclipse_model == AC_XCLIPSE_940 &&
       debug_get_bool_option("RADV_XCLIPSE_SECURE_HEAP", true)) {
      int secure_fd = open("/dev/dma_heap/system-secure-gpu_buffer-secure", O_RDONLY | O_CLOEXEC);
      pdev->xclipse_secure_heap = secure_fd >= 0;
      if (secure_fd >= 0)
         close(secure_fd);
   }
#endif
   memcpy(&pdev->syncobj_sync_type, &winsys_info.syncobj_sync_type, sizeof(pdev->syncobj_sync_type));

   if (pdev->info.xclipse_model != AC_XCLIPSE_NONE &&
       !quasar_soc_is_supported_xclipse(pdev->info.xclipse_model)) {
      result = vk_errorf(instance, VK_ERROR_INCOMPATIBLE_DRIVER,
                         "Quasar supports Xclipse 530, 540, 550, 920, 940, 950 and 960");
      goto fail;
   }

   for (uint32_t p = RADEON_CTX_PRIORITY_LOW; p <= RADEON_CTX_PRIORITY_REALTIME; p++) {
      if (winsys_info.global_priority_mask & BITFIELD_BIT(p))
         pdev->global_priority_mask |= radeon_to_vk_priority(p);
   }

   radv_init_dri_options(pdev);

   int num_sync_types = 0;
   if (pdev->syncobj_sync_type.features) {
      if (!pdev->info.has_timeline_syncobj && pdev->syncobj_sync_type.features & VK_SYNC_FEATURE_TIMELINE) {
         pdev->syncobj_sync_type.get_value = NULL;
         pdev->syncobj_sync_type.features &= ~VK_SYNC_FEATURE_TIMELINE;
      }
      pdev->sync_types[num_sync_types++] = &pdev->syncobj_sync_type;
      if (!(pdev->syncobj_sync_type.features & VK_SYNC_FEATURE_TIMELINE)) {
         pdev->emulated_timeline_sync_type = vk_sync_timeline_get_type(&pdev->syncobj_sync_type);
         pdev->sync_types[num_sync_types++] = &pdev->emulated_timeline_sync_type.sync;
      }
   }
   pdev->sync_types[num_sync_types++] = NULL;
   pdev->vk.supported_sync_types = pdev->sync_types;

   if (instance->vk.enabled_extensions.KHR_display) {
      pdev->wsi_master_fd = open(drm_device->nodes[DRM_NODE_PRIMARY], O_RDWR | O_CLOEXEC);
      if (pdev->wsi_master_fd >= 0) {
         uint32_t accel_working = 0;
         struct drm_amdgpu_info request = {.return_pointer = (uintptr_t)&accel_working,
                                           .return_size = sizeof(accel_working),
                                           .query = AMDGPU_INFO_ACCEL_WORKING};

         if (drm_ioctl_write(pdev->wsi_master_fd, DRM_AMDGPU_INFO, &request, sizeof(struct drm_amdgpu_info)) < 0 ||
             !accel_working) {
            close(pdev->wsi_master_fd);
            pdev->wsi_master_fd = -1;
         }
      }

      if (fd != -1)
         pdev->wsi_syncobj_fd = os_dupfd_cloexec(fd);
   }

   /* Allow all devices on a virtual winsys, otherwise do a basic support check. */
   if (!radv_is_gpu_supported(&pdev->info)) {
      if (RADV_DEBUG(instance, STARTUP))
         fprintf(stderr, "radv: info: device '%s' is not supported by RADV.\n", ac_get_family_name(pdev->info.family));
      result = VK_ERROR_INCOMPATIBLE_DRIVER;
      goto fail;
   }

   /* Vulkan requires either gfx or compute queues to be available.
    * Fail initialization if neither are present (e.g., decode-only configurations).
    */
   if (!pdev->info.ip[AMD_IP_GFX].num_queues && !pdev->info.ip[AMD_IP_COMPUTE].num_queues) {
      if (RADV_DEBUG(instance, STARTUP))
         fprintf(stderr, "radv: info: device '%s' has no gfx or compute queues available.\n",
                 ac_get_family_name(pdev->info.family));
      result = VK_ERROR_INCOMPATIBLE_DRIVER;
      goto fail;
   }

   pdev->addrlib = ac_addrlib_create(&pdev->info, &pdev->info.max_alignment);
   if (!pdev->addrlib) {
      result = VK_ERROR_INITIALIZATION_FAILED;
      goto fail;
   }

   pdev->use_llvm = RADV_DEBUG(instance, LLVM);
#if !AMD_LLVM_AVAILABLE
   if (pdev->use_llvm) {
      fprintf(stderr, "ERROR: LLVM compiler backend selected for radv, but LLVM support was not "
                      "enabled at build time.\n");
      abort();
   }
#elif !RADV_LLVM_BACKEND
   if (pdev->use_llvm) {
      fprintf(stderr, "ERROR: The LLVM compiler backend is only for debugging and not supported "
                      "in release builds of RADV!\n");
      pdev->use_llvm = false;
   }
#endif

#ifdef VK_USE_PLATFORM_ANDROID_KHR
   pdev->emulate_etc2 = !pdev->info.has_etc_support;
   pdev->emulate_astc = true;
#else
   pdev->emulate_etc2 = !pdev->info.has_etc_support && pdev->drirc.features.require_etc2;
   pdev->emulate_astc = pdev->drirc.features.require_astc;
#endif

   if (pdev->info.xclipse_model == AC_XCLIPSE_530) {
      /* Limit native sampling to 4x4 blocks on this core. */
      pdev->xclipse_native_astc =
         quasar_cached_integer("QUASAR_530_BC7_ASTC", "debug.quasar_530_bc7_astc", 10, 1) != 0;
      pdev->info.xclipse_astc_4x4 = pdev->xclipse_native_astc;
   }
   if ((pdev->info.xclipse_model == AC_XCLIPSE_540 || pdev->info.xclipse_model == AC_XCLIPSE_920) &&
       pdev->info.gfx11_shader_core) {
      /* Only expose the 4x4 descriptor path for these cores. */
      pdev->xclipse_native_astc =
         quasar_cached_integer("QUASAR_XCLIPSE_ASTC4", "debug.quasar_xclipse_astc4", 10, 1) != 0;
      pdev->info.xclipse_astc_4x4 = pdev->xclipse_native_astc;
   }
   if (pdev->info.xclipse_model == AC_XCLIPSE_550 || pdev->info.xclipse_model == AC_XCLIPSE_950 ||
       pdev->info.xclipse_model == AC_XCLIPSE_960) {
      /* The reference reports native ASTC for these shader cores. Limit the
       * hardware path to the formats supported by Quasar's descriptor code. */
      pdev->xclipse_native_astc = true;
      pdev->info.xclipse_astc_4x4 = true;
   }
   if (pdev->info.xclipse_model == AC_XCLIPSE_940) {
      const char *astc = getenv("RADV_XCLIPSE_BC_TRANSCODE_ASTC");
      pdev->xclipse_rgb8 = quasar_cached_integer("RADV_XCLIPSE_RGB8", "debug.radv_xclipse_rgb8", 10, 1) != 0;
      fprintf(stderr, "radv: Xclipse 940 RGB backing=%d (RADV_XCLIPSE_RGB8)\n", pdev->xclipse_rgb8);
      const char *bc7 = getenv("RADV_XCLIPSE_BC7_ASTC");
      const char *memory_trace = getenv("RADV_XCLIPSE_MEMORY_TRACE");
      pdev->xclipse_texture_features = quasar_texture_features();
      if (!quasar_xclipse_sampling_enabled())
         fprintf(stderr, "radv: Xclipse 940 NIR sampling lowerings disabled (RADV_XCLIPSE_SAMPLING)\n");
      const unsigned native = quasar_cached_integer("RADV_XCLIPSE_NATIVE_ASTC", "debug.radv_xclipse_native_astc", 10, 1);
      pdev->xclipse_bc7_astc = false;
      if (quasar_bcn_memory_profile_explicit()) {
         const unsigned profile = quasar_bcn_memory_profile();
         pdev->xclipse_bc7_astc_only = profile != QUASAR_BCN_PROFILE_FIDELITY;
         pdev->xclipse_bc7_astc_block = profile == QUASAR_BCN_PROFILE_ASTC_12 ? 12 : 8;
         pdev->xclipse_bc7_astc8 = profile != QUASAR_BCN_PROFILE_FIDELITY;
      } else {
         /* QUASAR_RAM keeps its BC4/BC5 memory carriers, but no longer forces
          * BC7 through lossy ASTC 12x12 by default. */
         pdev->xclipse_bc7_astc_only = quasar_cached_integer("QUASAR_BC7_ASTC_ONLY", "debug.quasar_bc7_astc_only", 10, 1) != 0;
         const unsigned astc_block = quasar_cached_integer("QUASAR_BC7_ASTC_BLOCK", "debug.quasar_bc7_astc_block", 10, 4);
         pdev->xclipse_bc7_astc_block = astc_block == 12 ? 12 : astc_block == 8 ? 8 : 4;
         const bool astc8 = quasar_cached_integer("QUASAR_BC7_ASTC_8X8", "debug.quasar_bc7_astc_8x8", 10, 0) != 0;
         if (astc8 && pdev->xclipse_bc7_astc_block == 4)
            pdev->xclipse_bc7_astc_block = 8;
         pdev->xclipse_bc7_astc8 = astc8 ||
            (pdev->xclipse_bc7_astc_only && pdev->xclipse_bc7_astc_block != 4);
      }
      /* RGB9E5 is used only for unsigned BC6H. Signed and mutable signedness
       * views retain their floating-point carriers. */
      pdev->xclipse_bc6h_rgb9e5 =
         quasar_cached_integer("QUASAR_BC6H_RGB9E5", "debug.quasar_bc6h_rgb9e5", 10, 1) != 0;
#if DETECT_OS_ANDROID
      pdev->xclipse_memory_trace_fd = -1;
      if (memory_trace && !strcmp(memory_trace, "1")) {
         const char *trace_path = getenv("RADV_XCLIPSE_MEMORY_TRACE_FILE");
         if (trace_path && trace_path[0]) {
            pdev->xclipse_memory_trace_fd = open(trace_path, O_WRONLY | O_APPEND | O_CREAT | O_CLOEXEC, 0600);
            pdev->xclipse_memory_trace = pdev->xclipse_memory_trace_fd >= 0;
            if (pdev->xclipse_memory_trace)
               radv_xclipse_memory_trace_log(pdev, "begin pid=%ld\n", (long)getpid());
         }
      }
#endif
      pdev->xclipse_native_astc = native == 1 || native == 2;
      pdev->info.xclipse_astc_4x4 = pdev->xclipse_native_astc;
      pdev->info.xclipse_astc_ldr = native == 2;
   }

   if (pdev->info.gfx11_shader_core) {
      /* Xclipse 540 has no native BC texture path. Use the decoder/upload
       * emulation already validated on the A56 so applications can discover
       * and sample BC textures without a per-process environment variable. */
      int bc = quasar_soc_is_supported_xclipse(pdev->info.xclipse_model);
      const char *e = getenv("RADV_XCLIPSE_BC_EMULATION");
      if (e) {
         bc = atoi(e);
      }
#ifdef __ANDROID__
      else {
         char pbuf[92] = {0};
         if (quasar_read_property("debug.radv_xclipse_bc_emulation", pbuf, sizeof(pbuf)) > 0 && pbuf[0])
            bc = atoi(pbuf);
      }
#endif
      pdev->emulate_bc = bc != 0;
      if (quasar_soc_is_supported_xclipse(pdev->info.xclipse_model)) {
         pdev->xclipse_bc_astc =
            quasar_cached_integer("QUASAR_BC5_ASTC", "debug.quasar_bc5_astc", 10, QUASAR_BC5_ASTC_DEFAULT) != 0;
         pdev->xclipse_bc5_astc_3d = pdev->xclipse_bc_astc &&
            quasar_cached_integer("QUASAR_BC5_ASTC_3D", "debug.quasar_bc5_astc_3d", 10, 1) != 0;
      }
      if (pdev->info.xclipse_model == AC_XCLIPSE_540)
         fprintf(stderr, "radv: Xclipse 540 BC image emulation %s (RADV_XCLIPSE_BC_EMULATION)\n",
                 pdev->emulate_bc ? "on" : "off");
   }
   /* The 4x4 carrier is the only native ASTC footprint on these cores.
    * Compact 2D images can omit raw blocks when their usage permits it. */
   if (pdev->emulate_bc && pdev->xclipse_native_astc &&
       (pdev->info.xclipse_model == AC_XCLIPSE_530 || pdev->info.xclipse_model == AC_XCLIPSE_540 ||
        pdev->info.xclipse_model == AC_XCLIPSE_920) && !quasar_bcn_memory_profile_explicit()) {
      pdev->xclipse_bc7_astc_only =
         quasar_cached_integer("QUASAR_BC7_ASTC_ONLY", "debug.quasar_bc7_astc_only", 10, 1) != 0;
      pdev->xclipse_bc7_astc_block = 4;
   }
   /* Storage aliasing depends on emulate_bc, which is only known here. */
   if (pdev->info.xclipse_model == AC_XCLIPSE_940) {
      pdev->xclipse_bc5_alias = pdev->emulate_bc &&
         quasar_cached_integer("RADV_XCLIPSE_BC5_ALIAS", "debug.radv_xclipse_bc5_alias", 10, quasar_ram_enabled());
      pdev->xclipse_bc5_astc_alias = pdev->emulate_bc &&
         quasar_cached_integer("RADV_XCLIPSE_BC5_ALIAS", "debug.radv_xclipse_bc5_alias", 10,
                               quasar_bc5_alias_default(quasar_ram_enabled(), pdev->xclipse_bc_astc));
      pdev->xclipse_bc7_alias = pdev->emulate_bc && !pdev->xclipse_bc7_astc8 &&
         quasar_cached_integer("RADV_XCLIPSE_BC7_ALIAS", "debug.radv_xclipse_bc7_alias", 10, 1);
   }
   /* Native BC4 probes failed; retain the validated upload decoder. */
   pdev->xclipse_native_bc4 = false;
   pdev->xclipse_wrapper_bc_features = radv_xclipse_wrapper_bc_features(pdev);
   pdev->xclipse_pops = quasar_cached_integer("RADV_XCLIPSE_POPS", "debug.radv_xclipse_pops", 10, 0) != 0;
   pdev->xclipse_pvrtc1 = pdev->info.xclipse_model == AC_XCLIPSE_940 &&
                          !radv_transfer_queue_enabled(pdev) && debug_get_bool_option("RADV_XCLIPSE_PVRTC1", true);

   const char *xclipse_name = radv_xclipse_display_name(pdev->info.xclipse_model);
   const char *name = xclipse_name ? xclipse_name : ac_get_family_name(pdev->info.family);
   snprintf(pdev->name, sizeof(pdev->name), "AMD RADV %s%s", name, radv_get_compiler_string(pdev));
   /* Quasar identity instead of upstream's "<marketing name> (RADV <chip>)": this is an
    * independent driver, not a RADV build for genuine AMD hardware, so the reported device
    * name should say so rather than leading with "AMD Radeon Graphics". */
   if (pdev->info.xclipse_model == AC_XCLIPSE_940 &&
       quasar_cached_integer("RADV_XCLIPSE_DEVICE_NAME_COMPAT", "debug.radv_xclipse_device_name_compat", 10, 0) != 0) {
      snprintf(pdev->marketing_name, sizeof(pdev->marketing_name), "AMD Radeon Graphics (RADV MAGELLAN CARL)");
      fprintf(stderr, "radv: Xclipse 940 compatibility deviceName enabled (RADV_XCLIPSE_DEVICE_NAME_COMPAT)\n");
   } else if (quasar_soc_is_supported_xclipse(pdev->info.xclipse_model)) {
      snprintf(pdev->marketing_name, sizeof(pdev->marketing_name), "Quasar Xclipse %s %s Mesa %s%s",
               radv_xclipse_model_number(pdev->info.xclipse_model), name, PACKAGE_VERSION,
               radv_get_compiler_string(pdev));
   } else {
      snprintf(pdev->marketing_name, sizeof(pdev->marketing_name), "Quasar %s Mesa %s%s", name, PACKAGE_VERSION,
               radv_get_compiler_string(pdev));
   }

   if (pdev->info.gfx_level >= GFX12)
      vk_warn_non_conformant_implementation("radv");

   radv_get_driver_uuid(&pdev->driver_uuid);
   radv_get_device_uuid(&pdev->info, &pdev->device_uuid);

   pdev->dcc_msaa_allowed = (instance->perftest_flags & RADV_PERFTEST_DCC_MSAA);

   pdev->use_fmask = pdev->info.compiler_info.has_fmask && !(RADV_DEBUG(instance, NO_FMASK));

   /* The second sampled descriptor carries the BC6H blue plane on GFX11.
    * FMASK and the split plane cannot share the same descriptor slot. */
   pdev->xclipse_bc6h_split = !pdev->use_fmask && !pdev->xclipse_bc6h_rgb9e5 &&
      pdev->info.compiler_info.descriptors.generation == GFX11 &&
      (pdev->info.xclipse_model == AC_XCLIPSE_530 || pdev->info.xclipse_model == AC_XCLIPSE_540 ||
       pdev->info.xclipse_model == AC_XCLIPSE_920 || pdev->info.xclipse_model == AC_XCLIPSE_940) &&
      quasar_cached_integer("QUASAR_BC6H_SPLIT", "debug.quasar_bc6h_split", 10, 1) != 0;
   pdev->xclipse_bc6h_dual_split = !pdev->use_fmask &&
      pdev->info.compiler_info.descriptors.generation == GFX11 &&
      pdev->info.xclipse_model == AC_XCLIPSE_940 &&
      quasar_cached_integer("QUASAR_BC6H_DUAL_SPLIT", "debug.quasar_bc6h_dual_split", 10, 1) != 0;
   pdev->force_64_byte_sampled_image = !pdev->use_fmask &&
      (pdev->drirc.debug.force_64_byte_sampled_image || pdev->xclipse_bc6h_split || pdev->xclipse_bc6h_dual_split);

   pdev->use_hiz = !(RADV_DEBUG(instance, NO_HIZ));

   if (pdev->info.gfx_level == GFX12) {
      const char *gfx12_hiz_wa_str = pdev->drirc.performance.gfx12_hiz_wa;

      pdev->gfx12_hiz_wa = RADV_GFX12_HIZ_WA_FULL; /* Default */

      if (strlen(gfx12_hiz_wa_str) > 0) {
         if (!strcmp(gfx12_hiz_wa_str, "disabled")) {
            pdev->gfx12_hiz_wa = RADV_GFX12_HIZ_WA_DISABLED;
         } else if (!strcmp(gfx12_hiz_wa_str, "partial")) {
            pdev->gfx12_hiz_wa = RADV_GFX12_HIZ_WA_PARTIAL;
         } else if (!strcmp(gfx12_hiz_wa_str, "full")) {
            pdev->gfx12_hiz_wa = RADV_GFX12_HIZ_WA_FULL;
         } else if (!strcmp(gfx12_hiz_wa_str, "full_rez")) {
            pdev->gfx12_hiz_wa = RADV_GFX12_HIZ_WA_FULL_REZ;
         } else {
            fprintf(stderr, "radv: Invalid value found for radv_gfx12_hiz_wa. "
                            "Accepted values are: disabled, partial, full or full_rez.\n");
         }
      }
   }

   pdev->use_ngg =
      (pdev->info.gfx_level >= GFX10 && pdev->info.family != CHIP_NAVI14 && !(RADV_DEBUG(instance, NO_NGG))) ||
      pdev->info.gfx_level >= GFX11;

   /* 0025: the 940's register map (gc_10_4_0_*_m2.h) has no hardware VS stage, no VGT_GS_MODE or
    * ESGS/GSVS rings and no VGT_STRMOUT_* registers; it has the GFX11 streamout counters (named
    * SPI_STRMOUT_* at the GDS_STRMOUT_* offsets). sgpu also skips the GDS/GWS/OA setup on
    * VANGOGH_LITE, so there is no GDS memory. The vendor driver keeps NGG with transform feedback
    * and uses ds_ordered_count + ds_add_gs_reg_rtn like GFX11. So every legacy VS/GS path is dead
    * here: always use NGG, GFX11 streamout, and memory instead of GDS for the shader query counters.
    */
   /* The A56 shares the m2 register map and uses the modern streamout path.
    * The option allows reverting it for comparisons on the 540. */
   const bool xclipse540_modern_ge = pdev->info.xclipse_model == AC_XCLIPSE_540 &&
      quasar_cached_integer("RADV_XCLIPSE_540_MODERN_GE", "debug.radv_xclipse_540_modern_ge", 10, 1) != 0;
   /* TITAN uses GFX11 streamout registers while retaining GFX10.3 geometry
    * command handling. Streamout is selected separately. */
   pdev->gfx11_ge = pdev->use_ngg &&
                    (pdev->info.xclipse_model == AC_XCLIPSE_940 || xclipse540_modern_ge ||
                     pdev->info.xclipse_model == AC_XCLIPSE_550 ||
                     pdev->info.xclipse_model == AC_XCLIPSE_950 ||
                     pdev->info.xclipse_model == AC_XCLIPSE_960);
   radv_get_optimal_tiling_layout_uuid(pdev, &pdev->optimal_tiling_layout_uuid);

   /* TODO: Investigate if NGG culling helps on GFX11. */
   /* P7.0: NGG culling is off on the Xclipse 940 (a GFX11 shader core behind a GFX10_3 front
    * end, like GFX11 itself where RADV already leaves it off). With it, any draw needing more than
    * one wave lost the whole command buffer on the S721B; RADV_DEBUG=nonggc made 8- and 16-quad
    * draws byte-identical to the vendor ICD, which also runs NGG in passthrough mode.
    * RADV_PERFTEST=nggc still turns it back on for A/B. */
   pdev->use_ngg_culling = pdev->use_ngg &&
                           (((pdev->info.gfx_level == GFX10 ||
                              (pdev->info.gfx_level == GFX10_3 && pdev->info.family != CHIP_RAPHAEL_MENDOCINO)) &&
                             !pdev->gfx11_ge) ||
                            instance->perftest_flags & RADV_PERFTEST_NGGC) &&
                           !(RADV_DEBUG(instance, NO_NGGC));

   pdev->emulate_ngg_gs_query_pipeline_stat = pdev->use_ngg && pdev->info.gfx_level < GFX11;

   pdev->emulate_mesh_shader_queries = pdev->info.gfx_level == GFX10_3;

   /* PKT3_LOAD_SH_REG_INDEX is supported on GFX8+, but it hangs with compute queues until GFX10.3. */
   pdev->load_grid_size_from_user_sgpr = pdev->info.gfx_level >= GFX10_3;
   pdev->xclipse_taskmesh_emul = quasar_soc_is_supported_xclipse(pdev->info.xclipse_model);

   pdev->use_dgc_eiv2 = pdev->info.has_execute_indirect_v2 && !RADV_DEBUG(instance, NO_DGC_EIV2);

   /* Determine the number of threads per wave for all stages. */
   pdev->cs_wave_size = 64;
   pdev->ps_wave_size = 64;
   pdev->ge_wave_size = 64;
   pdev->rt_wave_size = 64;

   if (pdev->info.gfx_level >= GFX10) {
      if (instance->perftest_flags & RADV_PERFTEST_CS_WAVE_32)
         pdev->cs_wave_size = 32;

      /* For pixel shaders, wave64 is recommended. */
      if (instance->perftest_flags & RADV_PERFTEST_PS_WAVE_32)
         pdev->ps_wave_size = 32;

      if (instance->perftest_flags & RADV_PERFTEST_GE_WAVE_32)
         pdev->ge_wave_size = 32;

      /* 0025: the Xclipse 940 runs its NGG geometry stages in wave32, as the vendor driver does (its
       * NGG GS and HS shaders are wave32). A wave64 NGG geometry shader draws nothing and hangs the
       * GPU there (vk-geom-probe gs_render). RADV_XCLIPSE_GE_WAVE64=1 keeps wave64 for A/B. */
      if (pdev->gfx11_ge) {
         const char *e = getenv("RADV_XCLIPSE_GE_WAVE64");
         if (!(e && e[0] == '1'))
            pdev->ge_wave_size = 32;
      }

      /* Default to 32 on RDNA as that gives better perf due to less issues with divergence.
       * On GFX12+, wave32 will also be required for a future dynamic VGPR allocation implementation.
       */
      if (radv_is_rt_wave64_enabled(pdev))
         pdev->rt_wave_size = 64;
      else
         pdev->rt_wave_size = 32;
   }

   radv_probe_video_decode(pdev);
   radv_probe_video_encode(pdev);

   radv_physical_device_init_mem_types(pdev);

   /* Xclipse shares system RAM with the CPU, so the GTT heap advertises ~8 GiB as device-local VRAM
    * and engines (RE9) size their streaming pools for that, until lmkd kills the game.
    * RADV_XCLIPSE_HEAP_MB caps the reported size of every device-local heap (the budget follows,
    * see radv_get_memory_budget_properties). Allocations beyond it are not refused.
    * QUASAR_RAM enables the 2 GiB preset; RADV_XCLIPSE_HEAP_MB=0 removes the cap.
    */
   if (pdev->info.xclipse_model == AC_XCLIPSE_940) {
      const uint64_t heap_cap =
         (uint64_t)debug_get_num_option("RADV_XCLIPSE_HEAP_MB", quasar_ram_enabled() ? 2048 : 0) << 20;
      for (uint32_t i = 0; heap_cap && i < pdev->memory_properties.memoryHeapCount; i++) {
         VkMemoryHeap *heap = &pdev->memory_properties.memoryHeaps[i];
         if ((heap->flags & VK_MEMORY_HEAP_DEVICE_LOCAL_BIT) && heap->size > heap_cap)
            heap->size = heap_cap;
      }
   }

   /* On 8 GiB TITAN devices, report a conservative local heap to reduce
    * streaming pool pressure. This is a reporting policy and does not
    * reserve physical memory or impose an allocation limit. */
   if (pdev->info.xclipse_model == AC_XCLIPSE_530) {
      const int preset = quasar_530_heap_preset_mb(quasar_memory_snapshot().total);
      const int mb = quasar_cached_integer("RADV_XCLIPSE_HEAP_MB", "debug.radv_xclipse_heap_mb", 10, preset);
      const uint64_t cap = mb > 0 && mb <= 65536 ? (uint64_t)mb << 20 : 0;
      const bool trace = quasar_cached_integer("QUASAR_530_MEMORY_TRACE", NULL, 10, 0) != 0;
      for (uint32_t i = 0; i < pdev->memory_properties.memoryHeapCount; ++i) {
         VkMemoryHeap *heap = &pdev->memory_properties.memoryHeaps[i];
         const uint64_t original = heap->size;
         if (cap && (heap->flags & VK_MEMORY_HEAP_DEVICE_LOCAL_BIT))
            heap->size = MIN2(heap->size, cap);
         if (trace || heap->size != original)
            fprintf(stderr, "quasar: Xclipse 530 heap %u flags=0x%x original=%llu MiB reported=%llu MiB\n",
                    i, heap->flags, (unsigned long long)(original >> 20), (unsigned long long)(heap->size >> 20));
      }
   }

   radv_physical_device_get_supported_extensions(pdev, &pdev->vk.supported_extensions);
   radv_physical_device_get_features(pdev, &pdev->vk.supported_features);

   struct stat primary_stat = {0}, render_stat = {0};

   pdev->available_nodes = drm_device->available_nodes;
   pdev->bus_info = *drm_device->businfo.pci;

   if ((drm_device->available_nodes & (1 << DRM_NODE_PRIMARY)) &&
       stat(drm_device->nodes[DRM_NODE_PRIMARY], &primary_stat) != 0) {
      result = vk_errorf(instance, VK_ERROR_INITIALIZATION_FAILED, "failed to stat DRM primary node %s",
                         drm_device->nodes[DRM_NODE_PRIMARY]);
      goto fail;
   }
   pdev->primary_devid = primary_stat.st_rdev;

   if ((drm_device->available_nodes & (1 << DRM_NODE_RENDER)) &&
       stat(drm_device->nodes[DRM_NODE_RENDER], &render_stat) != 0) {
      result = vk_errorf(instance, VK_ERROR_INITIALIZATION_FAILED, "failed to stat DRM render node %s",
                         drm_device->nodes[DRM_NODE_RENDER]);
      goto fail;
   }
   pdev->render_devid = render_stat.st_rdev;

   if (radv_device_get_cache_uuid(pdev, pdev->cache_uuid)) {
      result = vk_errorf(instance, VK_ERROR_INITIALIZATION_FAILED, "cannot generate UUID");
      goto fail;
   }

   /* The gpu id is already embedded in the uuid so we just pass "radv"
    * when creating the cache.
    */
   char buf[VK_UUID_SIZE * 2 + 1];
   mesa_bytes_to_hex(buf, pdev->cache_uuid, VK_UUID_SIZE);
   quasar_cache_platform_path(quasar_soc_is_supported_xclipse(pdev->info.xclipse_model),
                              (const void *)radv_device_get_cache_uuid);
   pdev->vk.disk_cache = disk_cache_create("RADV", buf, 0);

   pdev->disk_cache_meta =
      disk_cache_create_custom("RADV", buf, 0, "radv_builtin_shaders", 1024 * 1024 * 32 /* 32MiB */);

   radv_get_physical_device_properties(pdev);

   if ((RADV_DEBUG(instance, INFO)))
      ac_print_gpu_info(stdout, &pdev->info, fd);

   radv_init_physical_device_decoder(pdev);
   radv_init_physical_device_encoder(pdev);

   radv_physical_device_init_queue_table(pdev);

   /* We don't check the error code, but later check if it is initialized. */
   ac_init_perfcounters(&pdev->info, false, false, &pdev->ac_perfcounters);

   /* The WSI is structured as a layer on top of the driver, so this has
    * to be the last part of initialization (at least until we get other
    * semi-layers).
    */
   result = radv_init_wsi(pdev);
   if (result != VK_SUCCESS) {
      vk_error(instance, result);
      goto fail;
   }

   pdev->gs_table_depth = ac_get_gs_table_depth(pdev->info.gfx_level, pdev->info.family);

   ac_get_task_info(&pdev->info, &pdev->task_info);
   radv_get_binning_settings(pdev, &pdev->binning_settings);

   if (pdev->info.has_distributed_tess) {
      if (pdev->info.family == CHIP_FIJI || pdev->info.family >= CHIP_POLARIS10)
         pdev->tess_distribution_mode = V_028B6C_TRAPEZOIDS;
      else
         pdev->tess_distribution_mode = V_028B6C_DONUTS;
   } else {
      pdev->tess_distribution_mode = V_028B6C_NO_DIST;
   }

   *pdev_out = pdev;

   if (fd != -1)
      close(fd);
   fd = -1;

   return VK_SUCCESS;

fail:
   radv_physical_device_destroy(&pdev->vk);
fail_fd:
   if (fd != -1)
      close(fd);
   return result;
#endif
}

VkResult
create_drm_physical_device(struct vk_instance *vk_instance, struct _drmDevice *device, struct vk_physical_device **out)
{
#ifndef _WIN32
   if (!(device->available_nodes & (1 << DRM_NODE_RENDER)))
      return VK_ERROR_INCOMPATIBLE_DRIVER;
#ifdef HAVE_AMDGPU_VIRTIO
   const unsigned virtual_vendor = VIRTGPU_PCI_VENDOR_ID;
   const bool virtual_enabled = true;
#else
   const unsigned virtual_vendor = 0;
   const bool virtual_enabled = false;
#endif
   const bool pci = device->bustype == DRM_BUS_PCI;
   if (!quasar_device_accepts_drm((device->available_nodes & (1 << DRM_NODE_RENDER)) != 0,
                                 device->bustype == DRM_BUS_PLATFORM, pci,
                                 pci ? device->deviceinfo.pci->vendor_id : 0,
                                 ATI_VENDOR_ID, virtual_vendor, virtual_enabled))
      return VK_ERROR_INCOMPATIBLE_DRIVER;

   return radv_physical_device_try_create((struct radv_instance *)vk_instance, device,
                                          (struct radv_physical_device **)out);
#else
   return VK_SUCCESS;
#endif
}

static void
radv_get_physical_device_queue_family_properties(struct radv_physical_device *pdev, uint32_t *pCount,
                                                 VkQueueFamilyProperties **pQueueFamilyProperties)
{
   if (radv_xclipse_single_queue_family(pdev)) {
      if (!pQueueFamilyProperties) {
         *pCount = 1;
      } else if (*pCount) {
         *pQueueFamilyProperties[0] = (VkQueueFamilyProperties){
            .queueFlags = VK_QUEUE_GRAPHICS_BIT | VK_QUEUE_COMPUTE_BIT | VK_QUEUE_TRANSFER_BIT |
                          (radv_sparse_enabled(pdev) ? VK_QUEUE_SPARSE_BINDING_BIT : 0) |
                          (radv_tmz_enabled(pdev) ? VK_QUEUE_PROTECTED_BIT : 0),
            .queueCount = pdev->xclipse_taskmesh_emul ? 1 : pdev->info.ip[AMD_IP_GFX].num_queues,
            .timestampValidBits = 64,
            .minImageTransferGranularity = {1, 1, 1},
         };
         *pCount = 1;
      }
      return;
   }

   int num_queue_families = 0;
   int idx;

   if (radv_graphics_queue_enabled(pdev))
      num_queue_families++;

   if (radv_compute_queue_enabled(pdev))
      num_queue_families++;

   if (radv_video_decode_queue_enabled(pdev))
      num_queue_families++;

   if (radv_transfer_queue_enabled(pdev)) {
      num_queue_families++;
   }

   if (radv_video_encode_queue_enabled(pdev))
      num_queue_families++;

   if (radv_dedicated_sparse_queue_enabled(pdev)) {
      num_queue_families++;
   }

   if (pQueueFamilyProperties == NULL) {
      *pCount = num_queue_families;
      return;
   }

   if (!*pCount)
      return;

   idx = 0;
   if (radv_graphics_queue_enabled(pdev)) {
      /* Only GFX and SDMA support TMZ in hardware but SDMA has many issues and limitations that
       * prevent exposing that in a useful way. Applications that want protected contents can just
       * use the universal queue (ie. GFX) that supports everything.
       */
      if (*pCount >= 1) {
         *pQueueFamilyProperties[idx] = (VkQueueFamilyProperties){
            .queueFlags = VK_QUEUE_GRAPHICS_BIT | VK_QUEUE_COMPUTE_BIT | VK_QUEUE_TRANSFER_BIT |
                          VK_QUEUE_SPARSE_BINDING_BIT | (radv_tmz_enabled(pdev) ? VK_QUEUE_PROTECTED_BIT : 0),
            .queueCount = radv_emulated_graphics_queue_enabled(pdev) ? 2 : 1,
            .timestampValidBits = 64,
            .minImageTransferGranularity = (VkExtent3D){1, 1, 1},
         };
         idx++;
      }
   }

   if (radv_compute_queue_enabled(pdev)) {
      if (*pCount > idx) {
         *pQueueFamilyProperties[idx] = (VkQueueFamilyProperties){
            .queueFlags = VK_QUEUE_COMPUTE_BIT | VK_QUEUE_TRANSFER_BIT | VK_QUEUE_SPARSE_BINDING_BIT,
            .queueCount = pdev->info.ip[AMD_IP_COMPUTE].num_queues,
            .timestampValidBits = 64,
            .minImageTransferGranularity = (VkExtent3D){1, 1, 1},
         };
         idx++;
      }
   }

   if (radv_video_decode_queue_enabled(pdev)) {
      if (*pCount > idx) {
         *pQueueFamilyProperties[idx] = (VkQueueFamilyProperties){
            .queueFlags = VK_QUEUE_VIDEO_DECODE_BIT_KHR,
            .queueCount = pdev->info.ip[pdev->vid_decode_ip].num_queues,
            .timestampValidBits = pdev->info.video_caps.queue[pdev->vid_decode_ip].timestamp ? 64 : 0,
            .minImageTransferGranularity = (VkExtent3D){1, 1, 1},
         };
         idx++;
      }
   }

   if (radv_transfer_queue_enabled(pdev)) {
      if (*pCount > idx) {
         *pQueueFamilyProperties[idx] = (VkQueueFamilyProperties){
            .queueFlags = VK_QUEUE_TRANSFER_BIT | VK_QUEUE_SPARSE_BINDING_BIT,
            .queueCount = pdev->info.ip[AMD_IP_SDMA].num_queues,
            .timestampValidBits = 64,
            .minImageTransferGranularity = (VkExtent3D){1, 1, 1},
         };
         idx++;
      }
   }

   if (radv_video_encode_queue_enabled(pdev)) {
      if (*pCount > idx) {
         *pQueueFamilyProperties[idx] = (VkQueueFamilyProperties){
            .queueFlags = VK_QUEUE_VIDEO_ENCODE_BIT_KHR,
            .queueCount = pdev->info.ip[AMD_IP_VCN_ENC].num_queues,
            .timestampValidBits = pdev->info.video_caps.queue[AMD_IP_VCN_ENC].timestamp ? 64 : 0,
            .minImageTransferGranularity = (VkExtent3D){1, 1, 1},
         };
         idx++;
      }
   }

   if (radv_dedicated_sparse_queue_enabled(pdev)) {
      if (*pCount > idx) {
         *pQueueFamilyProperties[idx] = (VkQueueFamilyProperties){
            .queueFlags = VK_QUEUE_SPARSE_BINDING_BIT,
            .queueCount = 1,
            .timestampValidBits = 0,
            .minImageTransferGranularity = (VkExtent3D){1, 1, 1},
         };
         idx++;
      }
   }

   *pCount = idx;
}

static void
radv_get_global_queue_priorities(struct radv_physical_device *pdev, VkQueueFamilyGlobalPriorityProperties *prop)
{
   prop->priorityCount = 0;

   for (uint32_t p = VK_QUEUE_GLOBAL_PRIORITY_LOW; p <= VK_QUEUE_GLOBAL_PRIORITY_REALTIME; p <<= 1) {
      if (!(pdev->global_priority_mask & p))
         continue;

      prop->priorities[prop->priorityCount++] = p;
      assert(prop->priorityCount < VK_MAX_GLOBAL_PRIORITY_SIZE);
   }
}

VKAPI_ATTR void VKAPI_CALL
radv_GetPhysicalDeviceQueueFamilyProperties2(VkPhysicalDevice physicalDevice, uint32_t *pCount,
                                             VkQueueFamilyProperties2 *pQueueFamilyProperties)
{
   VK_FROM_HANDLE(radv_physical_device, pdev, physicalDevice);
   if (!pQueueFamilyProperties) {
      radv_get_physical_device_queue_family_properties(pdev, pCount, NULL);
      return;
   }
   VkQueueFamilyProperties *properties[] = {
      &pQueueFamilyProperties[0].queueFamilyProperties, &pQueueFamilyProperties[1].queueFamilyProperties,
      &pQueueFamilyProperties[2].queueFamilyProperties, &pQueueFamilyProperties[3].queueFamilyProperties,
      &pQueueFamilyProperties[4].queueFamilyProperties, &pQueueFamilyProperties[5].queueFamilyProperties,
   };
   radv_get_physical_device_queue_family_properties(pdev, pCount, properties);
   assert(*pCount <= 6);

   for (uint32_t i = 0; i < *pCount; i++) {
      vk_foreach_struct (sType, ext, pQueueFamilyProperties[i].pNext) {
         switch (sType) {
         case VK_STRUCTURE_TYPE_QUEUE_FAMILY_GLOBAL_PRIORITY_PROPERTIES: {
            VkQueueFamilyGlobalPriorityProperties *prop = (VkQueueFamilyGlobalPriorityProperties *)ext;

            radv_get_global_queue_priorities(pdev, prop);
            break;
         }
         case VK_STRUCTURE_TYPE_QUEUE_FAMILY_QUERY_RESULT_STATUS_PROPERTIES_KHR: {
            VkQueueFamilyQueryResultStatusPropertiesKHR *prop = (VkQueueFamilyQueryResultStatusPropertiesKHR *)ext;
            prop->queryResultStatusSupport =
               pQueueFamilyProperties[i].queueFamilyProperties.queueFlags & VK_QUEUE_VIDEO_ENCODE_BIT_KHR;
            break;
         }
         case VK_STRUCTURE_TYPE_QUEUE_FAMILY_VIDEO_PROPERTIES_KHR: {
            VkQueueFamilyVideoPropertiesKHR *prop = (VkQueueFamilyVideoPropertiesKHR *)ext;
            prop->videoCodecOperations = 0;
            if (pQueueFamilyProperties[i].queueFamilyProperties.queueFlags & VK_QUEUE_VIDEO_DECODE_BIT_KHR) {
               if (VIDEO_CODEC_H264DEC && pdev->info.video_caps.dec[AC_VIDEO_CODEC_AVC].supported)
                  prop->videoCodecOperations |= VK_VIDEO_CODEC_OPERATION_DECODE_H264_BIT_KHR;
               if (VIDEO_CODEC_H265DEC && pdev->info.video_caps.dec[AC_VIDEO_CODEC_HEVC].supported)
                  prop->videoCodecOperations |= VK_VIDEO_CODEC_OPERATION_DECODE_H265_BIT_KHR;
               if (VIDEO_CODEC_AV1DEC && pdev->info.video_caps.dec[AC_VIDEO_CODEC_AV1].supported)
                  prop->videoCodecOperations |= VK_VIDEO_CODEC_OPERATION_DECODE_AV1_BIT_KHR;
               if (VIDEO_CODEC_VP9DEC && pdev->info.video_caps.dec[AC_VIDEO_CODEC_VP9].supported &&
                   pdev->info.video_caps.dec[AC_VIDEO_CODEC_VP9].vp9.uncompressed_header_offset)
                  prop->videoCodecOperations |= VK_VIDEO_CODEC_OPERATION_DECODE_VP9_BIT_KHR;
            }
            if (pQueueFamilyProperties[i].queueFamilyProperties.queueFlags & VK_QUEUE_VIDEO_ENCODE_BIT_KHR) {
               if (VIDEO_CODEC_H264ENC && pdev->info.video_caps.enc[AC_VIDEO_CODEC_AVC].supported)
                  prop->videoCodecOperations |= VK_VIDEO_CODEC_OPERATION_ENCODE_H264_BIT_KHR;
               if (VIDEO_CODEC_H265ENC && pdev->info.video_caps.enc[AC_VIDEO_CODEC_HEVC].supported)
                  prop->videoCodecOperations |= VK_VIDEO_CODEC_OPERATION_ENCODE_H265_BIT_KHR;
               if (VIDEO_CODEC_AV1ENC && pdev->info.video_caps.enc[AC_VIDEO_CODEC_AV1].supported)
                  prop->videoCodecOperations |= VK_VIDEO_CODEC_OPERATION_ENCODE_AV1_BIT_KHR;
            }
            break;
         }
         case VK_STRUCTURE_TYPE_QUEUE_FAMILY_OWNERSHIP_TRANSFER_PROPERTIES_KHR: {
            VkQueueFamilyOwnershipTransferPropertiesKHR *prop = (VkQueueFamilyOwnershipTransferPropertiesKHR *)ext;
            prop->optimalImageTransferToQueueFamilies = ~0;
            break;
         }
         case VK_STRUCTURE_TYPE_QUEUE_FAMILY_OPTIMAL_IMAGE_TRANSFER_GRANULARITY_PROPERTIES_KHR: {
            VkQueueFamilyOptimalImageTransferGranularityPropertiesKHR *prop =
               (VkQueueFamilyOptimalImageTransferGranularityPropertiesKHR *)ext;
            if (pQueueFamilyProperties[i].queueFamilyProperties.queueFlags & VK_QUEUE_TRANSFER_BIT) {
               prop->optimalImageTransferGranularity = (VkExtent3D){16, 16, 8};
            } else {
               prop->optimalImageTransferGranularity = (VkExtent3D){1, 1, 1};
            }
            break;
         }
         default:
            break;
         }
      }
   }
}

#ifdef _WIN32
struct radeon_winsys_heap_info {
   uint64_t allocated_vram;
   uint64_t vram_usage;
   uint64_t allocated_vram_vis;
   uint64_t vram_vis_usage;
   uint64_t allocated_gtt;
   uint64_t gtt_usage;
};

static void
radv_query_heap_info(struct radv_physical_device *pdev, struct radeon_winsys_heap_info *heap_info)
{
   memset(heap_info, 0, sizeof(*heap_info));
}
#else
static void
radv_create_drm_device_locked(struct radv_physical_device *pdev)
{
   if (pdev->drm_device)
      return;

   UNUSED uint32_t drm_major, drm_minor;
   drmDevicePtr drm_device;
   ac_drm_device *dev;
   int fd = -1;
   int r;

   if (pdev->drm_device_type == RADV_DRM_DEVICE_AMDGPU || pdev->drm_device_type == RADV_DRM_DEVICE_VIRTIO) {
      r = drmGetDeviceFromDevId(pdev->render_devid, 0, &drm_device);
      if (r)
         return;

      const char *path = drm_device->nodes[DRM_NODE_RENDER];

      fd = open(path, O_RDWR | O_CLOEXEC);
      drmFreeDevice(&drm_device);
      if (fd < 0)
         return;
   }

   const bool is_virtio =
      pdev->drm_device_type == RADV_DRM_DEVICE_AMDGPU_VPIPE || pdev->drm_device_type == RADV_DRM_DEVICE_VIRTIO;

   r = ac_drm_device_initialize(fd, is_virtio, &drm_major, &drm_minor, &dev);
   if (fd != -1)
      close(fd);
   if (r)
      return;

   pdev->drm_device = dev;
}

static void
radv_query_heap_info(struct radv_physical_device *pdev, struct radeon_winsys_heap_info *heap_info)
{
   int r;

   memset(heap_info, 0, sizeof(*heap_info));

   simple_mtx_lock(&pdev->drm_device_mtx);
   radv_create_drm_device_locked(pdev);
   simple_mtx_unlock(&pdev->drm_device_mtx);

   if (!pdev->drm_device) {
      fprintf(stderr, "radv: Failed to create the DRM device for querying heap info.\n");
      return;
   }

   r = radv_amdgpu_winsys_query_heap_info(pdev->drm_device, heap_info);
   if (r)
      fprintf(stderr, "radv: Failed to query heap info.\n");
}
#endif

static void
radv_get_memory_budget_properties(VkPhysicalDevice physicalDevice,
                                  VkPhysicalDeviceMemoryBudgetPropertiesEXT *memoryBudget)
{
   VK_FROM_HANDLE(radv_physical_device, pdev, physicalDevice);
   VkPhysicalDeviceMemoryProperties *memory_properties = &pdev->memory_properties;
   struct radeon_winsys_heap_info heap_info = {0};

   radv_query_heap_info(pdev, &heap_info);

   /* For all memory heaps, the computation of budget is as follow:
    *	heap_budget = heap_size - global_heap_usage + app_heap_usage
    *
    * The Vulkan spec 1.1.97 says that the budget should include any
    * currently allocated device memory.
    *
    * Note that the application heap usages are not really accurate (eg.
    * in presence of shared buffers).
    */
   if (!pdev->info.has_dedicated_vram) {
      if (pdev->drirc.performance.enable_unified_heap_on_apu) {
         /* When the heaps are unified, only the visible VRAM heap is exposed on APUs. */
         assert(pdev->heaps == RADV_HEAP_VRAM_VIS);
         assert(pdev->memory_properties.memoryHeaps[0].flags == VK_MEMORY_HEAP_DEVICE_LOCAL_BIT);
         const uint8_t vram_vis_heap_idx = 0;

         /* Get the total heap size which is the visible VRAM heap size. */
         uint64_t total_heap_size = pdev->memory_properties.memoryHeaps[vram_vis_heap_idx].size;

         /* Get the different memory usages. */
         uint64_t vram_vis_internal_usage = heap_info.allocated_vram_vis + heap_info.allocated_vram;
         uint64_t gtt_internal_usage = heap_info.allocated_gtt;
         uint64_t total_internal_usage = vram_vis_internal_usage + gtt_internal_usage;
         uint64_t total_system_usage = heap_info.vram_vis_usage + heap_info.gtt_usage;
         uint64_t total_usage = MAX2(total_internal_usage, total_system_usage);

         /* Compute the total free space that can be allocated for this process across all heaps. */
         uint64_t total_free_space = total_heap_size - MIN2(total_heap_size, total_usage);

         memoryBudget->heapBudget[vram_vis_heap_idx] = total_free_space + total_internal_usage;
         memoryBudget->heapUsage[vram_vis_heap_idx] = total_internal_usage;
      } else {
         /* On APUs, the driver exposes fake heaps to the application because usually the carveout
          * is too small for games but the budgets need to be redistributed accordingly.
          */
         assert(pdev->heaps == (RADV_HEAP_GTT | RADV_HEAP_VRAM_VIS));
         assert(pdev->memory_properties.memoryHeaps[0].flags == 0); /* GTT */
         assert(pdev->memory_properties.memoryHeaps[1].flags == VK_MEMORY_HEAP_DEVICE_LOCAL_BIT);
         const uint8_t gtt_heap_idx = 0, vram_vis_heap_idx = 1;

         /* Get the visible VRAM/GTT heap sizes and internal usages. */
         uint64_t gtt_heap_size = pdev->memory_properties.memoryHeaps[gtt_heap_idx].size;
         uint64_t vram_vis_heap_size = pdev->memory_properties.memoryHeaps[vram_vis_heap_idx].size;

         uint64_t vram_vis_internal_usage = heap_info.allocated_vram_vis + heap_info.allocated_vram;
         uint64_t gtt_internal_usage = heap_info.allocated_gtt;

         /* Compute the total heap size, internal and system usage. */
         uint64_t total_heap_size = vram_vis_heap_size + gtt_heap_size;
         uint64_t total_internal_usage = vram_vis_internal_usage + gtt_internal_usage;
         uint64_t total_system_usage = heap_info.vram_vis_usage + heap_info.gtt_usage;

         uint64_t total_usage = MAX2(total_internal_usage, total_system_usage);

         /* Compute the total free space that can be allocated for this process across all heaps. */
         uint64_t total_free_space = total_heap_size - MIN2(total_heap_size, total_usage);

         /* Compute the remaining visible VRAM size for this process. */
         uint64_t vram_vis_free_space = vram_vis_heap_size - MIN2(vram_vis_heap_size, vram_vis_internal_usage);

         /* Distribute the total free space (2/3rd as VRAM and 1/3rd as GTT) to match the heap
          * sizes, and align down to the page size to be conservative.
          */
         vram_vis_free_space =
            ROUND_DOWN_TO(MIN2((total_free_space * 2) / 3, vram_vis_free_space), pdev->info.gart_page_size);
         uint64_t gtt_free_space = total_free_space - vram_vis_free_space;

         memoryBudget->heapBudget[vram_vis_heap_idx] = vram_vis_free_space + vram_vis_internal_usage;
         memoryBudget->heapUsage[vram_vis_heap_idx] = vram_vis_internal_usage;
         memoryBudget->heapBudget[gtt_heap_idx] = gtt_free_space + gtt_internal_usage;
         memoryBudget->heapUsage[gtt_heap_idx] = gtt_internal_usage;
      }
   } else {
      if (pdev->info.all_vram_visible && pdev->drirc.debug.hide_rebar_on_dgpu) {
         /* When resizable BAR is explicitly hidden to workaround game bugs, clamp the VRAM visible
          * system usage to the heap size because AMDGPU reports the same usage for both
          * visible/invisible VRAM, and substract that from the VRAM usage.
          */
         assert(pdev->heaps == (RADV_HEAP_VRAM | RADV_HEAP_GTT | RADV_HEAP_VRAM_VIS));
         const uint8_t vram_heap_idx = 0, gtt_heap_idx = 1, vram_vis_heap_idx = 2;

         /* GTT */
         const uint64_t gtt_internal_usage = heap_info.allocated_gtt;
         const uint64_t gtt_system_usage = heap_info.gtt_usage;
         const uint64_t gtt_total_usage = MAX2(gtt_internal_usage, gtt_system_usage);

         const uint64_t gtt_free_space = pdev->memory_properties.memoryHeaps[gtt_heap_idx].size -
                                         MIN2(pdev->memory_properties.memoryHeaps[gtt_heap_idx].size, gtt_total_usage);

         /* VRAM visible/invisible */
         const uint64_t vram_internal_usage = heap_info.allocated_vram;
         const uint64_t vram_vis_internal_usage = heap_info.allocated_vram_vis;
         uint64_t vram_system_usage = heap_info.vram_usage;
         const uint64_t vram_vis_system_usage =
            MIN2(vram_system_usage, pdev->memory_properties.memoryHeaps[vram_vis_heap_idx].size);

         vram_system_usage -= vram_vis_system_usage;

         const uint64_t vram_total_usage = MAX2(vram_internal_usage, vram_system_usage);
         const uint64_t vram_free_space =
            pdev->memory_properties.memoryHeaps[vram_heap_idx].size -
            MIN2(pdev->memory_properties.memoryHeaps[vram_heap_idx].size, vram_total_usage);

         const uint64_t vram_vis_total_usage = MAX2(vram_vis_internal_usage, vram_vis_system_usage);
         const uint64_t vram_vis_free_space =
            pdev->memory_properties.memoryHeaps[vram_vis_heap_idx].size -
            MIN2(pdev->memory_properties.memoryHeaps[vram_vis_heap_idx].size, vram_vis_total_usage);

         memoryBudget->heapBudget[gtt_heap_idx] = gtt_free_space + gtt_internal_usage;
         memoryBudget->heapUsage[gtt_heap_idx] = gtt_internal_usage;
         memoryBudget->heapBudget[vram_heap_idx] = vram_free_space + vram_internal_usage;
         memoryBudget->heapUsage[vram_heap_idx] = vram_internal_usage;
         memoryBudget->heapBudget[vram_vis_heap_idx] = vram_vis_free_space + vram_vis_internal_usage;
         memoryBudget->heapUsage[vram_vis_heap_idx] = vram_vis_internal_usage;
      } else {
         unsigned mask = pdev->heaps;
         unsigned heap = 0;
         while (mask) {
            uint64_t internal_usage = 0, system_usage = 0;
            unsigned type = 1u << u_bit_scan(&mask);

            switch (type) {
            case RADV_HEAP_VRAM:
               internal_usage = heap_info.allocated_vram;
               system_usage = heap_info.vram_usage;
               break;
            case RADV_HEAP_VRAM_VIS:
               internal_usage = heap_info.allocated_vram_vis;
               if (!(pdev->heaps & RADV_HEAP_VRAM))
                  internal_usage += heap_info.allocated_vram;
               system_usage = heap_info.vram_vis_usage;
               break;
            case RADV_HEAP_GTT:
               internal_usage = heap_info.allocated_gtt;
               system_usage = heap_info.gtt_usage;
               break;
            }

            uint64_t total_usage = MAX2(internal_usage, system_usage);

            uint64_t free_space = pdev->memory_properties.memoryHeaps[heap].size -
                                  MIN2(pdev->memory_properties.memoryHeaps[heap].size, total_usage);

            memoryBudget->heapBudget[heap] = free_space + internal_usage;
            memoryBudget->heapUsage[heap] = internal_usage;
            ++heap;
         }

         heap += quasar_memory_report_auxiliary(memory_properties, memoryBudget,
            pdev->quasar_heaps.alias, pdev->quasar_heaps.secure, heap_info.allocated_secure);
         assert(heap == memory_properties->memoryHeapCount);
      }
   }

   /* TITAN and VOYAGER share RAM with Android. Reflect current system headroom in the
    * budget when queried, without rejecting allocations. Keep an A/B switch
    * for the original RADV estimate. */
   const bool titan_dynamic_budget = pdev->info.xclipse_model == AC_XCLIPSE_530 &&
      quasar_cached_integer("QUASAR_530_DYNAMIC_BUDGET", "debug.quasar_530_dynamic_budget", 10, 1) != 0;
   const bool voyager_dynamic_budget = pdev->info.xclipse_model == AC_XCLIPSE_920 &&
      quasar_cached_integer("QUASAR_920_DYNAMIC_BUDGET", "debug.quasar_920_dynamic_budget", 10, 1) != 0;
   if ((pdev->info.xclipse_model == AC_XCLIPSE_940 && quasar_memory_limits_enabled()) ||
       titan_dynamic_budget || voyager_dynamic_budget)
      quasar_memory_limit_report(quasar_memory_snapshot(), getenv("RADV_XCLIPSE_MEMORY_RESERVE_MB"),
         memory_properties, memoryBudget);

   /* The heapBudget value must be less than or equal to VkMemoryHeap::size for each heap. */
   for (uint32_t i = 0; i < memory_properties->memoryHeapCount; i++) {
      memoryBudget->heapBudget[i] = MIN2(memory_properties->memoryHeaps[i].size, memoryBudget->heapBudget[i]);
   }

   /* The heapBudget and heapUsage values must be zero for array elements
    * greater than or equal to
    * VkPhysicalDeviceMemoryProperties::memoryHeapCount.
    */
   for (uint32_t i = memory_properties->memoryHeapCount; i < VK_MAX_MEMORY_HEAPS; i++) {
      memoryBudget->heapBudget[i] = 0;
      memoryBudget->heapUsage[i] = 0;
   }
}

VKAPI_ATTR void VKAPI_CALL
radv_GetPhysicalDeviceMemoryProperties2(VkPhysicalDevice physicalDevice,
                                        VkPhysicalDeviceMemoryProperties2 *pMemoryProperties)
{
   VK_FROM_HANDLE(radv_physical_device, pdev, physicalDevice);

   pMemoryProperties->memoryProperties = pdev->memory_properties;

   VkPhysicalDeviceMemoryBudgetPropertiesEXT *memory_budget =
      vk_find_struct(pMemoryProperties->pNext, PHYSICAL_DEVICE_MEMORY_BUDGET_PROPERTIES_EXT);
   if (memory_budget)
      radv_get_memory_budget_properties(physicalDevice, memory_budget);
}

VKAPI_ATTR void VKAPI_CALL
radv_GetPhysicalDeviceMultisamplePropertiesEXT(VkPhysicalDevice physicalDevice, VkSampleCountFlagBits samples,
                                               VkMultisamplePropertiesEXT *pMultisampleProperties)
{
   VK_FROM_HANDLE(radv_physical_device, pdev, physicalDevice);

   /* Note: update nir_shader_compiler_options.max_samples when changing this. */
   VkSampleCountFlagBits supported_samples = VK_SAMPLE_COUNT_2_BIT | VK_SAMPLE_COUNT_4_BIT | VK_SAMPLE_COUNT_8_BIT;
   if (pdev->info.gfx_level >= GFX10)
      supported_samples |= VK_SAMPLE_COUNT_1_BIT;

   if (pdev->info.gfx11_shader_core)
      supported_samples &= ~VK_SAMPLE_COUNT_8_BIT;

   if (samples & supported_samples) {
      pMultisampleProperties->maxSampleLocationGridSize = (VkExtent2D){2, 2};
   } else {
      pMultisampleProperties->maxSampleLocationGridSize = (VkExtent2D){0, 0};
   }
}

VKAPI_ATTR VkResult VKAPI_CALL
radv_GetPhysicalDeviceFragmentShadingRatesKHR(VkPhysicalDevice physicalDevice, uint32_t *pFragmentShadingRateCount,
                                              VkPhysicalDeviceFragmentShadingRateKHR *pFragmentShadingRates)
{
   VK_OUTARRAY_MAKE_TYPED(VkPhysicalDeviceFragmentShadingRateKHR, out, pFragmentShadingRates,
                          pFragmentShadingRateCount);

#define append_rate(w, h, s)                                                                                           \
   {                                                                                                                   \
      VkPhysicalDeviceFragmentShadingRateKHR rate = {                                                                  \
         .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FRAGMENT_SHADING_RATE_PROPERTIES_KHR,                              \
         .sampleCounts = s,                                                                                            \
         .fragmentSize = {.width = w, .height = h},                                                                    \
      };                                                                                                               \
      vk_outarray_append_typed(VkPhysicalDeviceFragmentShadingRateKHR, &out, r) *r = rate;                             \
   }

   for (uint32_t x = 2; x >= 1; x--) {
      for (uint32_t y = 2; y >= 1; y--) {
         VkSampleCountFlagBits samples;

         if (x == 1 && y == 1) {
            samples = ~0;
         } else {
            /* VRS coarse shading with 8x MSAA isn't supported:
             * - on GFX12 because the hw automatically clamps to 1x1
             * - on GFX11-11.7 due to random GPU hangs with VRS 2x2 (verified on NAVI33) and it's
             *   easier to disable it completely for all rates
             * - on GFX10.3 for consistency with newer generations and because this feature is
             *   useless
             */
            samples = VK_SAMPLE_COUNT_1_BIT | VK_SAMPLE_COUNT_2_BIT | VK_SAMPLE_COUNT_4_BIT;
         }

         append_rate(x, y, samples);
      }
   }
#undef append_rate

   return vk_outarray_status(&out);
}

/* VK_EXT_tooling_info */
VKAPI_ATTR VkResult VKAPI_CALL
radv_GetPhysicalDeviceToolProperties(VkPhysicalDevice physicalDevice, uint32_t *pToolCount,
                                     VkPhysicalDeviceToolProperties *pToolProperties)
{
   VK_FROM_HANDLE(radv_physical_device, pdev, physicalDevice);
   const struct radv_instance *instance = radv_physical_device_instance(pdev);
   VK_OUTARRAY_MAKE_TYPED(VkPhysicalDeviceToolProperties, out, pToolProperties, pToolCount);
   bool rgp_enabled, rmv_enabled, rra_enabled;
   uint32_t tool_count = 0;

   /* RGP */
   rgp_enabled = instance->vk.trace_mode & RADV_TRACE_MODE_RGP;
   if (rgp_enabled)
      tool_count++;

   /* RMV */
   rmv_enabled = instance->vk.trace_mode & VK_TRACE_MODE_RMV;
   if (rmv_enabled)
      tool_count++;

   /* RRA */
   rra_enabled = instance->vk.trace_mode & RADV_TRACE_MODE_RRA;
   if (rra_enabled)
      tool_count++;

   if (!pToolProperties) {
      *pToolCount = tool_count;
      return VK_SUCCESS;
   }

   if (rgp_enabled) {
      VkPhysicalDeviceToolProperties tool = {
         .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_TOOL_PROPERTIES,
         .name = "Radeon GPU Profiler",
         .version = "1.15",
         .description = "A ground-breaking low-level optimization tool that provides detailed "
                        "information on Radeon GPUs.",
         .purposes = VK_TOOL_PURPOSE_PROFILING_BIT | VK_TOOL_PURPOSE_TRACING_BIT |
                     /* VK_EXT_debug_marker is only exposed if SQTT is enabled. */
                     VK_TOOL_PURPOSE_ADDITIONAL_FEATURES_BIT | VK_TOOL_PURPOSE_DEBUG_MARKERS_BIT_EXT,
      };
      vk_outarray_append_typed(VkPhysicalDeviceToolProperties, &out, t) *t = tool;
   }

   if (rmv_enabled) {
      VkPhysicalDeviceToolProperties tool = {
         .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_TOOL_PROPERTIES,
         .name = "Radeon Memory Visualizer",
         .version = "1.6",
         .description = "A tool to allow you to gain a deep understanding of how your application "
                        "uses memory for graphics resources.",
         .purposes = VK_TOOL_PURPOSE_PROFILING_BIT | VK_TOOL_PURPOSE_TRACING_BIT,
      };
      vk_outarray_append_typed(VkPhysicalDeviceToolProperties, &out, t) *t = tool;
   }

   if (rra_enabled) {
      VkPhysicalDeviceToolProperties tool = {
         .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_TOOL_PROPERTIES,
         .name = "Radeon Raytracing Analyzer",
         .version = "1.2",
         .description = "A tool to investigate the performance of your ray tracing applications and "
                        "highlight potential bottlenecks.",
         .purposes = VK_TOOL_PURPOSE_PROFILING_BIT | VK_TOOL_PURPOSE_TRACING_BIT,
      };
      vk_outarray_append_typed(VkPhysicalDeviceToolProperties, &out, t) *t = tool;
   }

   return vk_outarray_status(&out);
}

struct matrix_prop {
   VkComponentTypeKHR a_type;
   VkComponentTypeKHR b_type;
   VkComponentTypeKHR c_type;
   VkComponentTypeKHR r_type;
   bool saturate;
};

static void
fill_matrix_prop_khr(struct __vk_outarray *base, struct matrix_prop *prop, void *fill_data)
{
   vk_outarray(VkCooperativeMatrixPropertiesKHR) *out = (void *)base;

   vk_outarray_append_typed(VkCooperativeMatrixPropertiesKHR, out, p)
   {
      *p = (struct VkCooperativeMatrixPropertiesKHR){.sType = VK_STRUCTURE_TYPE_COOPERATIVE_MATRIX_PROPERTIES_KHR,
                                                     .MSize = 16,
                                                     .NSize = 16,
                                                     .KSize = 16,
                                                     .AType = prop->a_type,
                                                     .BType = prop->b_type,
                                                     .CType = prop->c_type,
                                                     .ResultType = prop->r_type,
                                                     .saturatingAccumulation = prop->saturate,
                                                     .scope = VK_SCOPE_SUBGROUP_KHR};
   }
}

static void
fill_matrix_prop2_ext(struct __vk_outarray *base, struct matrix_prop *prop, void *fill_data)
{
   vk_outarray(VkCooperativeMatrixProperties2EXT) *out = (void *)base;
   bool saturate_flag = *(bool *)fill_data;

   if (prop->saturate && !saturate_flag)
      return;
   if (!prop->saturate && saturate_flag)
      return;

   vk_outarray_append_typed(VkCooperativeMatrixProperties2EXT, out, p)
   {
      *p = (struct VkCooperativeMatrixProperties2EXT){.sType = VK_STRUCTURE_TYPE_COOPERATIVE_MATRIX_PROPERTIES_2_EXT,
                                                      .MGranularity = 16,
                                                      .NGranularity = 16,
                                                      .KGranularity = 16,
                                                      .AType = prop->a_type,
                                                      .BType = prop->b_type,
                                                      .CType = prop->c_type,
                                                      .ResultType = prop->r_type};
   }
}

static void
fill_flexible_matrix_prop_nv(struct __vk_outarray *base, struct matrix_prop *prop, void *fill_data)
{
   vk_outarray(VkCooperativeMatrixFlexibleDimensionsPropertiesNV) *out = (void *)base;

   vk_outarray_append_typed(VkCooperativeMatrixFlexibleDimensionsPropertiesNV, out, p)
   {
      *p = (struct VkCooperativeMatrixFlexibleDimensionsPropertiesNV){
         .sType = VK_STRUCTURE_TYPE_COOPERATIVE_MATRIX_FLEXIBLE_DIMENSIONS_PROPERTIES_NV,
         .MGranularity = 16,
         .NGranularity = 16,
         .KGranularity = 16,
         .AType = prop->a_type,
         .BType = prop->b_type,
         .CType = prop->c_type,
         .ResultType = prop->r_type,
         .saturatingAccumulation = prop->saturate,
         .scope = VK_SCOPE_SUBGROUP_KHR};
   }
}

static void
fill_array_sizes_structs(const struct radv_physical_device *pdev, struct __vk_outarray *base,
                         void (*array_size_cb)(struct __vk_outarray *base, struct matrix_prop *prop, void *fill_data),
                         void *fill_data)
{
   /* The Vulkan spec says:
    * If some types are preferred over other types (e.g. for performance),
    * they should appear earlier in the list enumerated by
    * vkGetPhysicalDeviceCooperativeMatrixPropertiesKHR.
    */
   struct matrix_prop prop;

   /* Xclipse uses a subgroup ALU fallback, validated for FP16 x FP16 -> FP32. */
   if (pdev->info.xclipse_model == AC_XCLIPSE_940) {
      prop = (struct matrix_prop){
         .a_type = VK_COMPONENT_TYPE_FLOAT16_KHR,
         .b_type = VK_COMPONENT_TYPE_FLOAT16_KHR,
         .c_type = VK_COMPONENT_TYPE_FLOAT32_KHR,
         .r_type = VK_COMPONENT_TYPE_FLOAT32_KHR,
         .saturate = false,
      };
      (*array_size_cb)(base, &prop, fill_data);
      return;
   }

   if (pdev->info.gfx_level >= GFX11_7) {
      for (unsigned e5m2_a = 0; e5m2_a < 2; e5m2_a++) {
         for (unsigned e5m2_b = 0; e5m2_b < 2; e5m2_b++) {
            prop.saturate = false;
            prop.a_type = e5m2_a ? VK_COMPONENT_TYPE_FLOAT8_E5M2_EXT : VK_COMPONENT_TYPE_FLOAT8_E4M3_EXT;
            prop.b_type = e5m2_b ? VK_COMPONENT_TYPE_FLOAT8_E5M2_EXT : VK_COMPONENT_TYPE_FLOAT8_E4M3_EXT;
            prop.c_type = prop.r_type = VK_COMPONENT_TYPE_FLOAT32_KHR;
            (*array_size_cb)(base, &prop, fill_data);
         }
      }
   }

   for (unsigned asigned = 0; asigned < 2; asigned++) {
      for (unsigned bsigned = 0; bsigned < 2; bsigned++) {
         for (unsigned csigned = 0; csigned < 2; csigned++) {
            for (unsigned saturate = 0; saturate < 2; saturate++) {
               if (!csigned && saturate)
                  continue; /* The HW only supports signed acc. */

               prop.saturate = saturate;
               prop.a_type = asigned ? VK_COMPONENT_TYPE_SINT8_KHR : VK_COMPONENT_TYPE_UINT8_KHR;
               prop.b_type = bsigned ? VK_COMPONENT_TYPE_SINT8_KHR : VK_COMPONENT_TYPE_UINT8_KHR;
               prop.c_type = prop.r_type = csigned ? VK_COMPONENT_TYPE_SINT32_KHR : VK_COMPONENT_TYPE_UINT32_KHR;

               (*array_size_cb)(base, &prop, fill_data);
            }
         }
      }
   }

   for (unsigned fp32 = 0; fp32 < 2; fp32++) {
      for (unsigned bfloat = 0; bfloat < 2; bfloat++) {
         prop.saturate = false;
         prop.a_type = prop.b_type = bfloat ? VK_COMPONENT_TYPE_BFLOAT16_KHR : VK_COMPONENT_TYPE_FLOAT16_KHR;
         prop.c_type = prop.r_type = fp32 ? VK_COMPONENT_TYPE_FLOAT32_KHR : prop.a_type;

         if (!radv_bfloat16_enabled(pdev) && bfloat)
            continue;

         (*array_size_cb)(base, &prop, fill_data);
      }
   }
}

VKAPI_ATTR VkResult VKAPI_CALL
radv_GetPhysicalDeviceCooperativeMatrixPropertiesKHR(VkPhysicalDevice physicalDevice, uint32_t *pPropertyCount,
                                                     VkCooperativeMatrixPropertiesKHR *pProperties)
{
   VK_FROM_HANDLE(radv_physical_device, pdev, physicalDevice);
   VK_OUTARRAY_MAKE_TYPED(VkCooperativeMatrixPropertiesKHR, out, pProperties, pPropertyCount);
   fill_array_sizes_structs(pdev, &out.base, fill_matrix_prop_khr, NULL);
   return vk_outarray_status(&out);
}

VKAPI_ATTR VkResult VKAPI_CALL
radv_GetPhysicalDeviceCooperativeMatrixProperties2EXT(VkPhysicalDevice physicalDevice,
                                                      const VkPhysicalDeviceCooperativeMatrixInfo2EXT *info,
                                                      uint32_t *pPropertyCount,
                                                      VkCooperativeMatrixProperties2EXT *pProperties)
{
   VK_FROM_HANDLE(radv_physical_device, pdev, physicalDevice);
   VK_OUTARRAY_MAKE_TYPED(VkCooperativeMatrixProperties2EXT, out, pProperties, pPropertyCount);
   bool saturate_flag = !!(info->flags & VK_COOPERATIVE_MATRIX_SATURATING_ACCUMULATION_BIT_EXT);
   if (info->scope == VK_SCOPE_SUBGROUP_KHR)
      fill_array_sizes_structs(pdev, &out.base, fill_matrix_prop2_ext, (void *)&saturate_flag);
   return vk_outarray_status(&out);
}

VKAPI_ATTR VkResult VKAPI_CALL
radv_GetPhysicalDeviceCooperativeMatrixFlexibleDimensionsPropertiesNV(
   VkPhysicalDevice physicalDevice, uint32_t *pPropertyCount,
   VkCooperativeMatrixFlexibleDimensionsPropertiesNV *pProperties)
{
   VK_FROM_HANDLE(radv_physical_device, pdev, physicalDevice);
   VK_OUTARRAY_MAKE_TYPED(VkCooperativeMatrixFlexibleDimensionsPropertiesNV, out, pProperties, pPropertyCount);
   fill_array_sizes_structs(pdev, &out.base, fill_flexible_matrix_prop_nv, NULL);
   return vk_outarray_status(&out);
}

VKAPI_ATTR VkDeviceSize VKAPI_CALL
radv_GetPhysicalDeviceDescriptorSizeEXT(VkPhysicalDevice physicalDevice, VkDescriptorType descriptorType)
{
   VK_FROM_HANDLE(radv_physical_device, pdev, physicalDevice);

   switch (descriptorType) {
   case VK_DESCRIPTOR_TYPE_SAMPLER:
      return pdev->vk.properties.samplerDescriptorSize;
   case VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE:
   case VK_DESCRIPTOR_TYPE_INPUT_ATTACHMENT:
      return pdev->vk.properties.imageDescriptorSize;
   case VK_DESCRIPTOR_TYPE_STORAGE_IMAGE:
      return RADV_STORAGE_IMAGE_DESC_SIZE;
   case VK_DESCRIPTOR_TYPE_UNIFORM_TEXEL_BUFFER:
   case VK_DESCRIPTOR_TYPE_STORAGE_TEXEL_BUFFER:
      return radv_get_texel_buffer_desc_size(pdev);
   case VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER:
   case VK_DESCRIPTOR_TYPE_STORAGE_BUFFER:
   case VK_DESCRIPTOR_TYPE_ACCELERATION_STRUCTURE_KHR:
      return pdev->vk.properties.bufferDescriptorSize;
   default:
      return 0;
   }
}

/* Under the Wrapper the Xclipse 940 reports VK_DRIVER_ID_SAMSUNG_PROPRIETARY (see
 * radv_xclipse_driver_id()), and vkd3d-proton treats that ID as a tiler: it adds a full
 * attachment barrier after every render pass and records render-pass suspend/resume fixups,
 * which cost an immediate-mode GPU, and it skips its RADV workarounds. vkd3d-proton takes the
 * driver ID of a layered implementation's underlying Vulkan driver from VK_KHR_maintenance7's
 * layered API list, so describe this driver as layered over RADV there. The top-level ID, which
 * the Wrapper reads, is unchanged. RADV_XCLIPSE_LAYERED_RADV=0 disables the entry. */
VKAPI_ATTR void VKAPI_CALL
radv_GetPhysicalDeviceProperties2(VkPhysicalDevice physicalDevice, VkPhysicalDeviceProperties2 *pProperties)
{
   VK_FROM_HANDLE(radv_physical_device, pdev, physicalDevice);

   VkPhysicalDeviceLayeredApiPropertiesListKHR *list =
      vk_find_struct(pProperties->pNext, PHYSICAL_DEVICE_LAYERED_API_PROPERTIES_LIST_KHR);
   /* The common code overwrites the count with RADV's empty list. */
   const uint32_t capacity = list ? list->layeredApiCount : 0;

   vk_common_GetPhysicalDeviceProperties2(physicalDevice, pProperties);

   if (!list || pdev->vk.properties.driverID != VK_DRIVER_ID_SAMSUNG_PROPRIETARY ||
       !debug_get_bool_option("RADV_XCLIPSE_LAYERED_RADV", quasar_ram_enabled()))
      return;

   if (!list->pLayeredApis) {
      list->layeredApiCount = 1;
      return;
   }
   if (!capacity)
      return;
   list->layeredApiCount = 1;

   VkPhysicalDeviceLayeredApiPropertiesKHR *api = &list->pLayeredApis[0];
   api->vendorID = pdev->vk.properties.vendorID;
   api->deviceID = pdev->vk.properties.deviceID;
   api->layeredAPI = VK_PHYSICAL_DEVICE_LAYERED_API_VULKAN_KHR;
   snprintf(api->deviceName, sizeof(api->deviceName), "%s", pdev->vk.properties.deviceName);

   VkPhysicalDeviceLayeredApiVulkanPropertiesKHR *layered =
      vk_find_struct(api->pNext, PHYSICAL_DEVICE_LAYERED_API_VULKAN_PROPERTIES_KHR);
   if (!layered)
      return;

   /* Only VkPhysicalDeviceDriverProperties and VkPhysicalDeviceIDProperties may be chained here. */
   vk_common_GetPhysicalDeviceProperties2(physicalDevice, &layered->properties);
   VkPhysicalDeviceDriverProperties *driver =
      vk_find_struct(layered->properties.pNext, PHYSICAL_DEVICE_DRIVER_PROPERTIES);
   if (driver) {
      driver->driverID = VK_DRIVER_ID_MESA_RADV;
      snprintf(driver->driverName, VK_MAX_DRIVER_NAME_SIZE, "radv");
   }
}
