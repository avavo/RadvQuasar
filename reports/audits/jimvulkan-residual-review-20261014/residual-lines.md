# Linhas residuais, uma a uma

A coluna de código executável não é reduzida a ABI/dados. Coincidência textual também não estabelece autoria exclusiva.

| Arquivo:linha | Categoria | Código |
|---|---|---|
| include/android_stub/sync/sync.h:19 | verified_upstream_context | `#ifndef __SYS_CORE_SYNC_H` |
| include/android_stub/sync/sync.h:20 | verified_upstream_context | `#define __SYS_CORE_SYNC_H` |
| include/android_stub/sync/sync.h:40 | verified_upstream_context | `#include "../ndk/sync.h"` |
| include/android_stub/sync/sync.h:42 | verified_upstream_context | `__BEGIN_DECLS` |
| include/android_stub/sync/sync.h:45 | verified_upstream_context | `int sync_wait(int fd, int timeout);` |
| include/android_stub/sync/sync.h:47 | verified_upstream_context | `__END_DECLS` |
| include/android_stub/sync/sync.h:49 | verified_upstream_context | `#endif /* __SYS_CORE_SYNC_H */` |
| src/amd/addrlib/src/amdgpu_asic_addr.h:31 | build_or_preprocessor | `#define FAMILY_MGFX    0x93 //# 147 / Samsung Xclipse (MGFX gen 1-2)` |
| src/amd/common/ac_cmdbuf.c:19 | build_or_preprocessor | `#include <stdlib.h>` |
| src/amd/common/ac_cmdbuf.c:20 | build_or_preprocessor | `#ifdef __ANDROID__` |
| src/amd/common/ac_cmdbuf.c:21 | build_or_preprocessor | `#include <sys/system_properties.h>` |
| src/amd/common/ac_cmdbuf.c:22 | build_or_preprocessor | `#endif` |
| src/amd/common/ac_cmdbuf.h:324 | retained_executable_compatibility | `                                       ((reg) - prefix_name##_REG_OFFSET) >> 2) &#124;          \` |
| src/amd/common/ac_cmdbuf.h:325 | retained_executable_compatibility | `                     ((idx) << 28));                                                       \` |
| src/amd/common/ac_cmdbuf.h:753 | interface_declaration | `void ac_xclipse_va32_violation(uint64_t va, uint32_t address32_hi);` |
| src/amd/common/ac_descriptors.c:577 | retained_executable_compatibility | `   if (info->desc_gfx_level >= GFX11) {` |
| src/amd/common/ac_gpu_info.c:34 | build_or_preprocessor | `#include <string.h>` |
| src/amd/common/ac_gpu_info.c:35 | build_or_preprocessor | `#include <stdlib.h>` |
| src/amd/common/ac_gpu_info.c:36 | build_or_preprocessor | `#ifdef __ANDROID__` |
| src/amd/common/ac_gpu_info.c:37 | build_or_preprocessor | `#include <sys/system_properties.h>` |
| src/amd/common/ac_gpu_info.c:38 | build_or_preprocessor | `#endif` |
| src/amd/common/ac_gpu_info.c:290 | retained_executable_compatibility | `   STATIC_ASSERT(sizeof(struct ac_compiler_info) == 64);` |
| src/amd/common/ac_gpu_info.c:295 | retained_executable_compatibility | `   out->desc_gfx_level = info->desc_gfx_level;` |
| src/amd/common/ac_gpu_info.c:502 | retained_executable_compatibility | `   out->has_desc_resource_level = ((info->gfx_level >= GFX10 && info->gfx_level < GFX11) &#124;&#124;` |
| src/amd/common/ac_gpu_info.c:503 | retained_executable_compatibility | `                                   info->family == CHIP_GFX1156) &&` |
| src/amd/common/ac_gpu_info.c:504 | retained_executable_compatibility | `                                  !info->gfx11_shader_core;` |
| src/amd/common/ac_gpu_info.c:518 | retained_executable_compatibility | `         info->gb_addr_config = (uint32_t)want;` |
| src/amd/common/ac_gpu_info.c:633 | retained_executable_compatibility | `   if (device_info->device_id == 0x73a0) {` |
| src/amd/common/ac_gpu_info.c:634 | retained_executable_compatibility | `      info->all_vram_visible = false;` |
| src/amd/common/ac_gpu_info.c:646 | retained_executable_compatibility | `   if (device_info->device_id == 0x73a0)` |
| src/amd/common/ac_gpu_info.c:647 | retained_executable_compatibility | `      info->max_heap_size_kb = info->gart_size_kb;` |
| src/amd/common/ac_gpu_info.c:651 | build_or_preprocessor | `#ifndef RADV_XCLIPSE_BUILD` |
| src/amd/common/ac_gpu_info.c:652 | build_or_preprocessor | `#define RADV_XCLIPSE_BUILD "Mesa " PACKAGE_VERSION` |
| src/amd/common/ac_gpu_info.c:653 | build_or_preprocessor | `#endif` |
| src/amd/common/ac_gpu_info.c:655 | build_or_preprocessor | `#ifndef ANDROID_API_LEVEL` |
| src/amd/common/ac_gpu_info.c:656 | build_or_preprocessor | `#define ANDROID_API_LEVEL 0` |
| src/amd/common/ac_gpu_info.c:657 | build_or_preprocessor | `#endif` |
| src/amd/common/ac_gpu_info.c:754 | retained_executable_compatibility | `   info->xclipse_model = ac_detect_xclipse_model(device_info->device_id, device_info->chip_rev);` |
| src/amd/common/ac_gpu_info.c:821 | common_control_token | `         break;` |
| src/amd/common/ac_gpu_info.c:822 | retained_executable_compatibility | `      case FAMILY_MGFX:` |
| src/amd/common/ac_gpu_info.c:1086 | retained_executable_compatibility | `   if (info->family_id == FAMILY_MGFX)` |
| src/amd/common/ac_gpu_info.c:1087 | retained_executable_compatibility | `      info->family_id = FAMILY_VGH;` |
| src/amd/common/ac_gpu_info.h:111 | interface_declaration | `   enum amd_gfx_level desc_gfx_level;` |
| src/amd/common/ac_gpu_info.h:241 | interface_declaration | `enum ac_xclipse_model {` |
| src/amd/common/ac_linux_drm.c:9 | build_or_preprocessor | `#include "util/simple_mtx.h"` |
| src/amd/common/ac_linux_drm.c:11 | build_or_preprocessor | `#include "util/os_time.h"` |
| src/amd/common/ac_linux_drm.c:17 | build_or_preprocessor | `#include <android/log.h>` |
| src/amd/common/ac_linux_drm.c:18 | build_or_preprocessor | `#include "drm-uapi/drm.h"` |
| src/amd/common/ac_linux_drm.c:497 | retained_executable_compatibility | `   if (ret)` |
| src/amd/common/ac_linux_drm.c:498 | retained_executable_compatibility | `      return ret;` |
| src/amd/common/ac_surface.c:4279 | retained_executable_compatibility | `      surf->cmask_size = 0;` |
| src/amd/common/amd_family.c:172 | hardware_target_name | `      return "gfx1100";` |
| src/amd/compiler/aco_insert_waitcnt.cpp:950 | common_control_token | `      return;` |
| src/amd/compiler/instruction_selection/aco_select_nir.cpp:14 | build_or_preprocessor | `#include "ac_shader_util.h"` |
| src/amd/vulkan/meta/radv_meta_copy.c:400 | retained_executable_compatibility | `         } else if (radv_bc_emulation_format(dst_image->vk.format) != VK_FORMAT_UNDEFINED) {` |
| src/amd/vulkan/meta/radv_meta_copy.c:402 | retained_executable_compatibility | `                                &pCopyBufferToImageInfo->pRegions[r].imageSubresource,` |
| src/amd/vulkan/meta/radv_meta_copy.c:403 | retained_executable_compatibility | `                                pCopyBufferToImageInfo->pRegions[r].imageOffset,` |
| src/amd/vulkan/meta/radv_meta_copy.c:404 | retained_executable_compatibility | `                                pCopyBufferToImageInfo->pRegions[r].imageExtent);` |
| src/amd/vulkan/meta/radv_meta_copy.c:470 | retained_executable_compatibility | `            if (radv_bc_emulation_format(dst_image->vk.format) != VK_FORMAT_UNDEFINED)` |
| src/amd/vulkan/meta/radv_meta_copy.c:472 | retained_executable_compatibility | `                                   region->imageOffset, region->imageExtent);` |
| src/amd/vulkan/meta/radv_meta_copy.c:473 | common_control_token | `            else` |
| src/amd/vulkan/meta/radv_meta_copy.c:480 | retained_executable_compatibility | `      if (format_layout != UTIL_FORMAT_LAYOUT_ASTC && radv_bc_emulation_format(dst_image->vk.format) != VK_FORMAT_UNDEFINED)` |
| src/amd/vulkan/meta/radv_meta_copy.c:1017 | retained_executable_compatibility | `            if (radv_bc_emulation_format(dst_image->vk.format) != VK_FORMAT_UNDEFINED)` |
| src/amd/vulkan/meta/radv_meta_copy.c:1021 | common_control_token | `            else` |
| src/amd/vulkan/meta/radv_meta_copy.c:1029 | retained_executable_compatibility | `      if (format_layout != UTIL_FORMAT_LAYOUT_ASTC && radv_bc_emulation_format(dst_image->vk.format) != VK_FORMAT_UNDEFINED)` |
| src/amd/vulkan/nir/radv_nir_lower_descriptors.c:19 | retained_executable_compatibility | `   enum amd_gfx_level desc_gfx_level;` |
| src/amd/vulkan/nir/radv_nir_lower_descriptors.c:787 | retained_executable_compatibility | `      .desc_gfx_level = compiler_info->ac->desc_gfx_level,` |
| src/amd/vulkan/radv_android.c:19 | build_or_preprocessor | `#include "drm-uapi/drm_fourcc.h"` |
| src/amd/vulkan/radv_android.c:23 | build_or_preprocessor | `#include "vk_common_entrypoints.h"` |
| src/amd/vulkan/radv_android.c:133 | retained_executable_compatibility | `         mod_info = (VkImageDrmFormatModifierExplicitCreateInfoEXT){` |
| src/amd/vulkan/radv_android.c:134 | retained_executable_compatibility | `            .sType = VK_STRUCTURE_TYPE_IMAGE_DRM_FORMAT_MODIFIER_EXPLICIT_CREATE_INFO_EXT,` |
| src/amd/vulkan/radv_android.c:135 | retained_executable_compatibility | `            .drmFormatModifier = DRM_FORMAT_MOD_LINEAR,` |
| src/amd/vulkan/radv_android.c:136 | retained_executable_compatibility | `            .drmFormatModifierPlaneCount = 1,` |
| src/amd/vulkan/radv_android.c:137 | retained_executable_compatibility | `            .pPlaneLayouts = layouts,` |
| src/amd/vulkan/radv_android.c:180 | interface_declaration | `VKAPI_ATTR VkResult VKAPI_CALL` |
| src/amd/vulkan/radv_android.c:181 | interface_declaration | `radv_QueueSignalReleaseImageANDROID(VkQueue queue_h, uint32_t waitSemaphoreCount,` |
| src/amd/vulkan/radv_android.c:182 | interface_declaration | `                                    const VkSemaphore *pWaitSemaphores, VkImage image_h,` |
| src/amd/vulkan/radv_android.c:183 | interface_declaration | `                                    int *pNativeFenceFd)` |
| src/amd/vulkan/radv_android.c:192 | retained_executable_compatibility | `   return vk_common_QueueSignalReleaseImageANDROID(queue_h, waitSemaphoreCount, pWaitSemaphores,` |
| src/amd/vulkan/radv_android.c:193 | retained_executable_compatibility | `                                                   image_h, pNativeFenceFd);` |
| src/amd/vulkan/radv_buffer_view.c:68 | retained_executable_compatibility | `   ac_build_buffer_descriptor(pdev->info.desc_gfx_level, &ac_state, state);` |
| src/amd/vulkan/radv_cmd_buffer.c:1447 | retained_executable_compatibility | `      for (unsigned i = 0; i < MAX_BIND_POINTS; i++)` |
| src/amd/vulkan/radv_cmd_buffer.c:1448 | retained_executable_compatibility | `         vk_object_base_init(&device->vk, &cmd_buffer->descriptors[i].push_set.set.base, VK_OBJECT_TYPE_DESCRIPTOR_SET);` |
| src/amd/vulkan/radv_cmd_buffer.c:1450 | retained_executable_compatibility | `      cmd_buffer->accel_struct_buffers = _mesa_pointer_set_create(NULL);` |
| src/amd/vulkan/radv_cmd_buffer.c:1451 | retained_executable_compatibility | `      cmd_buffer->ray_history = UTIL_DYNARRAY_INIT;` |
| src/amd/vulkan/radv_cmd_buffer.c:1452 | retained_executable_compatibility | `      list_inithead(&cmd_buffer->msrtss_transients);` |
| src/amd/vulkan/radv_cmd_buffer.c:3511 | retained_executable_compatibility | `      radeon_set_sh_reg(R_00B834_COMPUTE_PGM_HI, S_00B834_DATA(va >> 40));` |
| src/amd/vulkan/radv_cmd_buffer.c:3638 | interface_declaration | `static int` |
| src/amd/vulkan/radv_cmd_buffer.c:3639 | interface_declaration | `radv_xclipse_stages_at(void)` |
| src/amd/vulkan/radv_cmd_buffer.c:3762 | retained_executable_compatibility | `   if (pdev->info.pci_id == 0x73a0) {` |
| src/amd/vulkan/radv_cmd_buffer.c:3763 | retained_executable_compatibility | `      const int reuse = radv_xclipse_ngg_reuse_depth();` |
| src/amd/vulkan/radv_cmd_buffer.c:3764 | retained_executable_compatibility | `      if (reuse >= 0)` |
| src/amd/vulkan/radv_cmd_buffer.c:3765 | retained_executable_compatibility | `         radeon_set_context_reg(R_028838_PA_CL_NGG_CNTL, S_028838_VERTEX_REUSE_DEPTH(reuse));` |
| src/amd/vulkan/radv_cmd_buffer.c:4113 | retained_executable_compatibility | `      radeon_set_uconfig_reg(0x030904, vgt_gs_out_prim_type);` |
| src/amd/vulkan/radv_cmd_buffer.c:4514 | retained_executable_compatibility | `   if (pdev->info.pci_id == 0x73a0) {` |
| src/amd/vulkan/radv_cmd_buffer.c:4515 | retained_executable_compatibility | `      const int off = radv_xclipse_stages_at();` |
| src/amd/vulkan/radv_cmd_buffer.c:4516 | retained_executable_compatibility | `      if (off > 0)` |
| src/amd/vulkan/radv_cmd_buffer.c:4517 | retained_executable_compatibility | `         radeon_set_context_reg(R_028000_DB_RENDER_CONTROL + (unsigned)off * 4, stages);` |
| src/amd/vulkan/radv_cmd_buffer.c:5365 | retained_executable_compatibility | `   } else if (pdev->info.gfx_level >= GFX10) {` |
| src/amd/vulkan/radv_cmd_buffer.c:13956 | retained_executable_compatibility | `         for (unsigned i = 0; i < MAX_RTS; i++) {` |
| src/amd/vulkan/radv_cmd_buffer.c:13957 | retained_executable_compatibility | `            sx_mrt_blend_opt[i] =` |
| src/amd/vulkan/radv_cmd_buffer.c:13958 | retained_executable_compatibility | `               S_028760_COLOR_COMB_FCN(V_028760_OPT_COMB_NONE) &#124; S_028760_ALPHA_COMB_FCN(V_028760_OPT_COMB_NONE);` |
| src/amd/vulkan/radv_cmd_buffer.c:14746 | retained_executable_compatibility | `   if (unlikely(pdev->info.pci_id == 0x73a0) && cmd_buffer->state.last_vgt_shader &&` |
| src/amd/vulkan/radv_cmd_buffer.c:14747 | retained_executable_compatibility | `       cmd_buffer->state.last_vgt_shader->info.has_ngg_culling)` |
| src/amd/vulkan/radv_cmd_buffer.c:14748 | retained_executable_compatibility | `      cmd_buffer->state.flush_bits &#124;= RADV_CMD_FLAG_VGT_FLUSH;` |
| src/amd/vulkan/radv_descriptors.h:68 | retained_executable_compatibility | `   ac_build_raw_buffer_descriptor(pdev->info.desc_gfx_level, pdev->info.compiler_info.has_desc_resource_level, va,` |
| src/amd/vulkan/radv_device.c:1226 | retained_executable_compatibility | `   bool gfx11_isa = pdev->info.gfx11_shader_core;` |
| src/amd/vulkan/radv_device.c:1237 | retained_executable_compatibility | `            .gfx11_isa = gfx11_isa,` |
| src/amd/vulkan/radv_formats.c:305 | interface_declaration | `VkFormat` |
| src/amd/vulkan/radv_formats.c:306 | interface_declaration | `radv_bc_emulation_format(VkFormat format)` |
| src/amd/vulkan/radv_formats.c:343 | retained_executable_compatibility | `   if (pdev->emulate_bc && radv_bc_emulation_format(format) != VK_FORMAT_UNDEFINED)` |
| src/amd/vulkan/radv_formats.h:155 | interface_declaration | `bool radv_xclipse_is_native_astc(const struct radv_physical_device *pdev, VkFormat format);` |
| src/amd/vulkan/radv_formats.h:156 | interface_declaration | `bool radv_xclipse_is_native_etc2(const struct radv_physical_device *pdev, VkFormat format);` |
| src/amd/vulkan/radv_image.c:344 | retained_executable_compatibility | `   if (image->vk.samples > 1 && pdev->info.gfx_level < GFX11 && !pdev->use_fmask)` |
| src/amd/vulkan/radv_image.c:621 | retained_executable_compatibility | `      else if (radv_bc_emulation_format(image->vk.format) != VK_FORMAT_UNDEFINED)` |
| src/amd/vulkan/radv_image.c:2040 | retained_executable_compatibility | `         const struct radv_physical_device *pdev = radv_device_physical(device);` |
| src/amd/vulkan/radv_image.c:2044 | retained_executable_compatibility | `         bool skip_linear_meta = image->planes[0].surface.is_linear;` |
| src/amd/vulkan/radv_image_view.c:722 | retained_executable_compatibility | `      radv_image_view_make_descriptor(iview, device, format, &components, false, disable_compression,` |
| src/amd/vulkan/radv_image_view.c:724 | retained_executable_compatibility | `      radv_image_view_make_descriptor(iview, device, format, &components, true, disable_compression,` |
| src/amd/vulkan/radv_instance.c:22 | build_or_preprocessor | `#include <android/log.h>` |
| src/amd/vulkan/radv_instance.c:23 | build_or_preprocessor | `#include <unistd.h>` |
| src/amd/vulkan/radv_physical_device.c:21 | build_or_preprocessor | `#include <unistd.h>` |
| src/amd/vulkan/radv_physical_device.c:23 | build_or_preprocessor | `#include "util/os_time.h"` |
| src/amd/vulkan/radv_physical_device.c:72 | build_or_preprocessor | `#if DETECT_OS_ANDROID` |
| src/amd/vulkan/radv_physical_device.c:73 | build_or_preprocessor | `#include <sys/system_properties.h>` |
| src/amd/vulkan/radv_physical_device.c:74 | build_or_preprocessor | `#include <android/log.h>` |
| src/amd/vulkan/radv_physical_device.c:75 | build_or_preprocessor | `#include <dlfcn.h>` |
| src/amd/vulkan/radv_physical_device.c:489 | build_or_preprocessor | `#if DETECT_OS_ANDROID` |
| src/amd/vulkan/radv_physical_device.c:495 | build_or_preprocessor | `#endif` |
| src/amd/vulkan/radv_physical_device.c:518 | build_or_preprocessor | `#if DETECT_OS_ANDROID` |
| src/amd/vulkan/radv_physical_device.c:681 | retained_executable_compatibility | `   pdev->xclipse_pal_heap_index = -1;` |
| src/amd/vulkan/radv_physical_device.c:1377 | retained_executable_compatibility | `      .NV_geometry_shader_passthrough = true,` |
| src/amd/vulkan/radv_physical_device.c:1378 | retained_executable_compatibility | `      .NV_viewport_array2 = true,` |
| src/amd/vulkan/radv_physical_device.c:1379 | retained_executable_compatibility | `      .NV_viewport_swizzle = true,` |
| src/amd/vulkan/radv_physical_device.c:1442 | retained_executable_compatibility | `      .textureCompressionBC = !pdev->info.gfx11_shader_core &#124;&#124; pdev->emulate_bc,` |
| src/amd/vulkan/radv_physical_device.c:2207 | retained_executable_compatibility | `      device_type = VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU;` |
| src/amd/vulkan/radv_physical_device.c:2208 | retained_executable_compatibility | `   } else if (pdev->info.has_dedicated_vram) {` |
| src/amd/vulkan/radv_physical_device.c:3490 | build_or_preprocessor | `#endif` |
| src/amd/vulkan/radv_physical_device.c:3566 | retained_executable_compatibility | `   supported_device &#124;= device->bustype == DRM_BUS_PLATFORM;` |
| src/amd/vulkan/radv_physical_device.c:4053 | retained_executable_compatibility | `         if (pdev->xclipse_pal_heap_index >= 0 && heap == (unsigned)pdev->xclipse_pal_heap_index) {` |
| src/amd/vulkan/radv_physical_device.c:4054 | retained_executable_compatibility | `            const uint64_t pal_size = memory_properties->memoryHeaps[heap].size;` |
| src/amd/vulkan/radv_physical_device.h:162 | interface_declaration | `   bool xclipse_native_etc2;` |
| src/amd/vulkan/radv_physical_device.h:169 | interface_declaration | `   int xclipse_pal_heap_index;` |
| src/amd/vulkan/radv_queue.c:29 | build_or_preprocessor | `#include "amdgfxregs.h"` |
| src/amd/vulkan/radv_queue.c:32 | build_or_preprocessor | `#ifdef __ANDROID__` |
| src/amd/vulkan/radv_queue.c:33 | build_or_preprocessor | `#include <sys/system_properties.h>` |
| src/amd/vulkan/radv_queue.c:34 | build_or_preprocessor | `#endif` |
| src/amd/vulkan/radv_queue.c:759 | retained_executable_compatibility | `   if (radv_xclipse_needs_ctx_init(pdev)) {` |
| src/amd/vulkan/radv_queue.c:776 | retained_executable_compatibility | `      .gfx10 =` |
| src/amd/vulkan/radv_queue.c:780 | retained_executable_compatibility | `            .cache_cb_gl2 = radv_xclipse_cb_gl2(),` |
| src/amd/vulkan/radv_queue.c:781 | retained_executable_compatibility | `            .cache_db_gl2 = radv_xclipse_cb_gl2(),` |
| src/amd/vulkan/radv_queue.c:901 | retained_executable_compatibility | `   if (pdev->info.gfx11_shader_core) {` |
| src/amd/vulkan/radv_queue.c:902 | retained_executable_compatibility | `      ac_pm4_set_reg(pm4, R_036020_CP_PERFMON_CNTL,` |
| src/amd/vulkan/radv_queue.c:903 | retained_executable_compatibility | `                     S_036020_PERFMON_STATE(V_036020_CP_PERFMON_STATE_STOP_COUNTING));` |
| src/amd/vulkan/radv_radeon_winsys.h:61 | interface_declaration | `                      RADEON_FLAG_XCLIPSE_CACHEABLE = (1 << 18),` |
| src/amd/vulkan/radv_radeon_winsys.h:179 | interface_declaration | `   bool imported; /* came in via from_fd/from_ptr, not created here */` |
| src/amd/vulkan/radv_shader.c:1672 | retained_executable_compatibility | `   if (gfx_level == GFX10_3 && !info->is_ngg)` |
| src/amd/vulkan/radv_shader.c:1673 | retained_executable_compatibility | `      return false;` |
| src/amd/vulkan/radv_shader.c:3558 | retained_executable_compatibility | `   if (compiler_info->hw.gfx11_isa)` |
| src/amd/vulkan/radv_shader.c:3559 | retained_executable_compatibility | `      aco_info->gfx_level = GFX11;` |
| src/amd/vulkan/winsys/amdgpu/radv_amdgpu_bo.c:37 | build_or_preprocessor | `#include <stdint.h>` |
| src/amd/vulkan/winsys/amdgpu/radv_amdgpu_bo.c:38 | build_or_preprocessor | `#include <stdlib.h>` |
| src/amd/vulkan/winsys/amdgpu/radv_amdgpu_bo.c:39 | build_or_preprocessor | `#ifdef __ANDROID__` |
| src/amd/vulkan/winsys/amdgpu/radv_amdgpu_bo.c:40 | build_or_preprocessor | `#include <sys/system_properties.h>` |
| src/amd/vulkan/winsys/amdgpu/radv_amdgpu_bo.c:41 | build_or_preprocessor | `#endif` |
| src/amd/vulkan/winsys/amdgpu/radv_amdgpu_bo.c:544 | retained_executable_compatibility | `   if ((flags & RADEON_FLAG_32BIT) && va && (uint32_t)(va >> 32) != ws->info.address32_hi)` |
| src/amd/vulkan/winsys/amdgpu/radv_amdgpu_bo.c:545 | retained_executable_compatibility | `      ac_xclipse_va32_violation(va, ws->info.address32_hi);` |
| src/amd/vulkan/winsys/amdgpu/radv_amdgpu_bo.c:632 | retained_executable_compatibility | `   if (xclipse_memguard_reject(ws, size))` |
| src/amd/vulkan/winsys/amdgpu/radv_amdgpu_bo.c:633 | retained_executable_compatibility | `      return VK_ERROR_OUT_OF_DEVICE_MEMORY;` |
| src/amd/vulkan/winsys/amdgpu/radv_amdgpu_bo.c:637 | retained_executable_compatibility | `   if (!replay_address) {` |
| src/amd/vulkan/winsys/amdgpu/radv_amdgpu_bo.c:639 | retained_executable_compatibility | `      if (reused) {` |
| src/amd/vulkan/winsys/amdgpu/radv_amdgpu_bo.c:640 | retained_executable_compatibility | `         reused->priority = priority;` |
| src/amd/vulkan/winsys/amdgpu/radv_amdgpu_bo.c:641 | retained_executable_compatibility | `         *out_bo = &reused->base;` |
| src/amd/vulkan/winsys/amdgpu/radv_amdgpu_bo.c:642 | retained_executable_compatibility | `         return VK_SUCCESS;` |
| src/amd/vulkan/winsys/amdgpu/radv_amdgpu_bo.c:670 | retained_executable_compatibility | `   if ((flags & RADEON_FLAG_32BIT) && va && (uint32_t)(va >> 32) != ws->info.address32_hi)` |
| src/amd/vulkan/winsys/amdgpu/radv_amdgpu_bo.c:671 | retained_executable_compatibility | `      ac_xclipse_va32_violation(va, ws->info.address32_hi);` |
| src/amd/vulkan/winsys/amdgpu/radv_amdgpu_bo.c:679 | retained_executable_compatibility | `   if (ws->info.vram_size_kb == 0 &&` |
| src/amd/vulkan/winsys/amdgpu/radv_amdgpu_bo.c:680 | retained_executable_compatibility | `       initial_domain & RADEON_DOMAIN_VRAM) {` |
| src/amd/vulkan/winsys/amdgpu/radv_amdgpu_bo.c:682 | retained_executable_compatibility | `      initial_domain = (initial_domain & ~RADEON_DOMAIN_VRAM) &#124; RADEON_DOMAIN_GTT;` |
| src/amd/vulkan/winsys/amdgpu/radv_amdgpu_bo.c:980 | retained_executable_compatibility | `   bo->base.imported = true;` |
| src/amd/vulkan/winsys/amdgpu/radv_amdgpu_bo.c:1080 | retained_executable_compatibility | `   bo->base.imported = true;` |
| src/amd/vulkan/winsys/amdgpu/radv_amdgpu_bo.c:1090 | retained_executable_compatibility | `   if (ws->info.pci_id == 0x73a0)` |
| src/amd/vulkan/winsys/amdgpu/radv_amdgpu_bo.c:1091 | retained_executable_compatibility | `      bo->base.is_local = true;` |
| src/amd/vulkan/winsys/amdgpu/radv_amdgpu_cs.c:13 | build_or_preprocessor | `#include <sys/system_properties.h>` |
| src/amd/vulkan/winsys/amdgpu/radv_amdgpu_cs.c:26 | build_or_preprocessor | `#include <android/log.h>` |
| src/amd/vulkan/winsys/amdgpu/radv_amdgpu_cs.c:661 | common_control_token | `      return;` |
| src/amd/vulkan/winsys/amdgpu/radv_amdgpu_cs.c:666 | retained_executable_compatibility | `   if (bo->base.is_local)` |
| src/compiler/spirv/vtn_variables.c:1554 | common_control_token | `      break;` |
| src/compiler/spirv/vtn_variables.c:1556 | retained_executable_compatibility | `   case SpvDecorationPassthroughNV:` |
| src/util/disk_cache_os.c:1029 | build_or_preprocessor | `#endif` |
| src/util/disk_cache_os.c:1030 | build_or_preprocessor | `#if DETECT_OS_ANDROID && !defined(SHADER_CACHE_DISABLE_BY_DEFAULT)` |
| src/util/disk_cache_os.c:1033 | retained_executable_compatibility | `      disable_by_default = false;` |
| src/util/os_misc.c:180 | retained_executable_compatibility | `os_get_android_option_uncached(const char *name)` |
| src/util/u_gralloc/meson.build:38 | build_or_preprocessor | `# XCLIPSE: read Samsung gralloc handles directly.` |
| src/util/u_gralloc/meson.build:39 | build_or_preprocessor | `if with_amd_vk` |
| src/util/u_gralloc/meson.build:40 | build_or_preprocessor | `  c_args_for_u_gralloc += '-DHAS_SAMSUNG_GRALLOC'` |
| src/util/u_gralloc/meson.build:41 | build_or_preprocessor | `endif` |
| src/util/u_gralloc/u_gralloc_fallback.c:46 | build_or_preprocessor | `#ifdef HAS_SAMSUNG_GRALLOC` |
| src/util/u_gralloc/u_gralloc_fallback.c:149 | build_or_preprocessor | `#ifdef HAS_SAMSUNG_GRALLOC` |
| src/util/u_gralloc/u_gralloc_fallback.c:151 | retained_executable_compatibility | `   if (sec_ret != -ENOENT)` |
| src/util/u_gralloc/u_gralloc_fallback.c:152 | retained_executable_compatibility | `      return sec_ret;` |
| src/util/u_gralloc/u_gralloc_fallback.c:153 | build_or_preprocessor | `#endif` |
| src/vulkan/runtime/vk_drm_syncobj.c:415 | retained_executable_compatibility | `   if (sync_file >= 0)` |
| src/vulkan/vulkan-android.sym:7 | interface_declaration | `		vk_icdGetInstanceProcAddr;` |
| src/vulkan/vulkan-android.sym:8 | interface_declaration | `		vk_icdGetPhysicalDeviceProcAddr;` |
| src/vulkan/vulkan-android.sym:9 | interface_declaration | `		vk_icdNegotiateLoaderICDInterfaceVersion;` |
