/* SPDX-License-Identifier: MIT */
#include "meta/radv_meta.h"
#include "radv_formats.h"
#include "radv_cs.h"
#include "quasar_bc_format.h"
#include "quasar_meta_bc.h"
#include "quasar_diagnostics.h"

static const uint32_t code_r8_2d[] = {
#include "quasar_rgtc_r8_2d_spv.h"
};
static const uint32_t code_r8s_2d[] = {
#include "quasar_rgtc_r8s_2d_spv.h"
};
static const uint32_t code_rg8_2d[] = {
#include "quasar_rgtc_rg8_2d_spv.h"
};
static const uint32_t code_rg8s_2d[] = {
#include "quasar_rgtc_rg8s_2d_spv.h"
};
static const uint32_t code_rgba8_2d[] = {
#include "quasar_bptc_rgba8_2d_spv.h"
};
static const uint32_t code_f16_2d[] = {
#include "quasar_bptc_f16_2d_spv.h"
};
static const uint32_t code_r8_3d[] = {
#include "quasar_rgtc_r8_3d_spv.h"
};
static const uint32_t code_r8s_3d[] = {
#include "quasar_rgtc_r8s_3d_spv.h"
};
static const uint32_t code_rg8_3d[] = {
#include "quasar_rgtc_rg8_3d_spv.h"
};
static const uint32_t code_rg8s_3d[] = {
#include "quasar_rgtc_rg8s_3d_spv.h"
};
static const uint32_t code_rgba8_3d[] = {
#include "quasar_bptc_rgba8_3d_spv.h"
};
static const uint32_t code_f16_3d[] = {
#include "quasar_bptc_f16_3d_spv.h"
};
static const uint32_t code_split_2d[] = {
#include "quasar_bptc_split_2d_spv.h"
};
static const uint32_t code_split_3d[] = {
#include "quasar_bptc_split_3d_spv.h"
};
static const uint32_t code_rgb9e5_2d[] = {
#include "quasar_bptc_rgb9e5_2d_spv.h"
};
static const uint32_t code_rgb9e5_3d[] = {
#include "quasar_bptc_rgb9e5_3d_spv.h"
};
static const uint32_t code_bc3_2d[] = {
#include "quasar_carrier_bc3_2d_spv.h"
};
static const uint32_t code_bc3_3d[] = {
#include "quasar_carrier_bc3_3d_spv.h"
};
static const uint32_t code_r11_2d[] = {
#include "quasar_carrier_r11_2d_spv.h"
};
static const uint32_t code_r11_3d[] = {
#include "quasar_carrier_r11_3d_spv.h"
};
static const uint32_t code_rg11_2d[] = {
#include "quasar_carrier_rg11_2d_spv.h"
};
static const uint32_t code_rg11_3d[] = {
#include "quasar_carrier_rg11_3d_spv.h"
};
static const uint32_t code_bc3_buf_2d[] = {
#include "quasar_carrier_bc3_buf_2d_spv.h"
};
static const uint32_t code_bc3_buf_3d[] = {
#include "quasar_carrier_bc3_buf_3d_spv.h"
};
static const uint32_t code_r11_buf_2d[] = {
#include "quasar_carrier_r11_buf_2d_spv.h"
};
static const uint32_t code_r11_buf_3d[] = {
#include "quasar_carrier_r11_buf_3d_spv.h"
};
static const uint32_t code_rg11_buf_2d[] = {
#include "quasar_carrier_rg11_buf_2d_spv.h"
};
static const uint32_t code_rg11_buf_3d[] = {
#include "quasar_carrier_rg11_buf_3d_spv.h"
};

static const uint32_t code_bc4_2d[] = {
#include "quasar_carrier_bc4_2d_spv.h"
};
static const uint32_t code_bc4_3d[] = {
#include "quasar_carrier_bc4_3d_spv.h"
};
static const uint32_t code_bc4_buf_2d[] = {
#include "quasar_carrier_bc4_buf_2d_spv.h"
};
static const uint32_t code_bc4_buf_3d[] = {
#include "quasar_carrier_bc4_buf_3d_spv.h"
};
static const uint32_t code_astc5_2d[] = {
#include "quasar_carrier_astc5_2d_spv.h"
};
static const uint32_t code_astc5_3d[] = {
#include "quasar_carrier_astc5_3d_spv.h"
};
static const uint32_t code_astc5_buf_2d[] = {
#include "quasar_carrier_astc5_buf_2d_spv.h"
};
static const uint32_t code_astc5_buf_3d[] = {
#include "quasar_carrier_astc5_buf_3d_spv.h"
};
static const uint32_t code_astc8_2d[] = {
#include "quasar_bc7_astc8_2d_spv.h"
};
static const uint32_t code_astc8_3d[] = {
#include "quasar_bc7_astc8_3d_spv.h"
};

static const uint32_t code_astc8_buffer[] = {
#include "quasar_bc7_astc8_buffer_spv.h"
};
static const uint32_t code_astc12_image[] = {
#include "quasar_bc7_astc12_image_spv.h"
};
static const uint32_t code_astc12_buffer[] = {
#include "quasar_bc7_astc12_buffer_spv.h"
};

static const uint32_t code_astc8_readback[] = {
#include "quasar_bc7_astc8_readback_spv.h"
};

static const uint32_t code_astc4_bc7_image[] = {
#include "quasar_bc7_astc4_image_spv.h"
};
static const uint32_t code_astc4_bc7_buffer[] = {
#include "quasar_bc7_astc4_buffer_spv.h"
};
static const uint32_t code_astc4_bc7_image_3d[] = {
#include "quasar_bc7_astc4_3d_image_spv.h"
};
static const uint32_t code_astc4_bc7_buffer_3d[] = {
#include "quasar_bc7_astc4_3d_buffer_spv.h"
};

struct quasar_bc_program { VkFormat target; bool volume; const uint32_t *code; size_t bytes; bool buffer; bool bc4; bool bc7_astc4; bool split; };
static const struct quasar_bc_program programs[] = {
   {VK_FORMAT_R8_UNORM, false, code_r8_2d, sizeof(code_r8_2d)},
   {VK_FORMAT_R8_SNORM, false, code_r8s_2d, sizeof(code_r8s_2d)},
   {VK_FORMAT_R8G8_UNORM, false, code_rg8_2d, sizeof(code_rg8_2d)},
   {VK_FORMAT_R8G8_SNORM, false, code_rg8s_2d, sizeof(code_rg8s_2d)},
   {VK_FORMAT_R8G8B8A8_UNORM, false, code_rgba8_2d, sizeof(code_rgba8_2d)},
   {VK_FORMAT_R16G16B16A16_SFLOAT, false, code_f16_2d, sizeof(code_f16_2d)},
   {VK_FORMAT_R8_UNORM, true, code_r8_3d, sizeof(code_r8_3d)},
   {VK_FORMAT_R8_SNORM, true, code_r8s_3d, sizeof(code_r8s_3d)},
   {VK_FORMAT_R8G8_UNORM, true, code_rg8_3d, sizeof(code_rg8_3d)},
   {VK_FORMAT_R8G8_SNORM, true, code_rg8s_3d, sizeof(code_rg8s_3d)},
   {VK_FORMAT_R8G8B8A8_UNORM, true, code_rgba8_3d, sizeof(code_rgba8_3d)},
   {VK_FORMAT_R16G16B16A16_SFLOAT, true, code_f16_3d, sizeof(code_f16_3d)},
   {VK_FORMAT_BC3_UNORM_BLOCK, false, code_bc3_2d, sizeof(code_bc3_2d)},
   {VK_FORMAT_BC3_UNORM_BLOCK, true, code_bc3_3d, sizeof(code_bc3_3d)},
   {VK_FORMAT_EAC_R11_UNORM_BLOCK, false, code_r11_2d, sizeof(code_r11_2d)},
   {VK_FORMAT_EAC_R11_UNORM_BLOCK, true, code_r11_3d, sizeof(code_r11_3d)},
   {VK_FORMAT_EAC_R11G11_UNORM_BLOCK, false, code_rg11_2d, sizeof(code_rg11_2d)},
   {VK_FORMAT_EAC_R11G11_UNORM_BLOCK, true, code_rg11_3d, sizeof(code_rg11_3d)},
   {VK_FORMAT_BC3_UNORM_BLOCK, false, code_bc3_buf_2d, sizeof(code_bc3_buf_2d), true},
   {VK_FORMAT_BC3_UNORM_BLOCK, true, code_bc3_buf_3d, sizeof(code_bc3_buf_3d), true},
   {VK_FORMAT_EAC_R11_UNORM_BLOCK, false, code_r11_buf_2d, sizeof(code_r11_buf_2d), true},
   {VK_FORMAT_EAC_R11_UNORM_BLOCK, true, code_r11_buf_3d, sizeof(code_r11_buf_3d), true},
   {VK_FORMAT_EAC_R11G11_UNORM_BLOCK, false, code_rg11_buf_2d, sizeof(code_rg11_buf_2d), true},
   {VK_FORMAT_EAC_R11G11_UNORM_BLOCK, true, code_rg11_buf_3d, sizeof(code_rg11_buf_3d), true},
   {VK_FORMAT_BC3_UNORM_BLOCK, false, code_bc4_2d, sizeof(code_bc4_2d), false, true},
   {VK_FORMAT_BC3_UNORM_BLOCK, true, code_bc4_3d, sizeof(code_bc4_3d), false, true},
   {VK_FORMAT_BC3_UNORM_BLOCK, false, code_bc4_buf_2d, sizeof(code_bc4_buf_2d), true, true},
   {VK_FORMAT_BC3_UNORM_BLOCK, true, code_bc4_buf_3d, sizeof(code_bc4_buf_3d), true, true},
   {VK_FORMAT_R16G16_SFLOAT, false, code_split_2d, sizeof(code_split_2d), false, false, false, true},
   {VK_FORMAT_R16G16_SFLOAT, true, code_split_3d, sizeof(code_split_3d), false, false, false, true},
   {VK_FORMAT_E5B9G9R9_UFLOAT_PACK32, false, code_rgb9e5_2d, sizeof(code_rgb9e5_2d)},
   {VK_FORMAT_E5B9G9R9_UFLOAT_PACK32, true, code_rgb9e5_3d, sizeof(code_rgb9e5_3d)},
   {VK_FORMAT_ASTC_4x4_UNORM_BLOCK, false, code_astc5_2d, sizeof(code_astc5_2d)},
   {VK_FORMAT_ASTC_4x4_UNORM_BLOCK, true, code_astc5_3d, sizeof(code_astc5_3d)},
   {VK_FORMAT_ASTC_4x4_UNORM_BLOCK, false, code_astc5_buf_2d, sizeof(code_astc5_buf_2d), true},
   {VK_FORMAT_ASTC_4x4_UNORM_BLOCK, true, code_astc5_buf_3d, sizeof(code_astc5_buf_3d), true},
   {VK_FORMAT_ASTC_8x8_UNORM_BLOCK, false, code_astc8_2d, sizeof(code_astc8_2d)},
   {VK_FORMAT_ASTC_8x8_UNORM_BLOCK, true, code_astc8_3d, sizeof(code_astc8_3d)},
   {VK_FORMAT_ASTC_8x8_UNORM_BLOCK, false, code_astc8_buffer, sizeof(code_astc8_buffer), true},
   {VK_FORMAT_ASTC_12x12_UNORM_BLOCK, false, code_astc12_image, sizeof(code_astc12_image)},
   {VK_FORMAT_ASTC_12x12_UNORM_BLOCK, false, code_astc12_buffer, sizeof(code_astc12_buffer), true},
   {VK_FORMAT_ASTC_4x4_UNORM_BLOCK, false, code_astc4_bc7_image, sizeof(code_astc4_bc7_image), false, false, true},
   {VK_FORMAT_ASTC_4x4_UNORM_BLOCK, false, code_astc4_bc7_buffer, sizeof(code_astc4_bc7_buffer), true, false, true},
   {VK_FORMAT_ASTC_4x4_UNORM_BLOCK, true, code_astc4_bc7_image_3d, sizeof(code_astc4_bc7_image_3d), false, false, true},
   {VK_FORMAT_ASTC_4x4_UNORM_BLOCK, true, code_astc4_bc7_buffer_3d, sizeof(code_astc4_bc7_buffer_3d), true, false, true},
   {VK_FORMAT_BC7_UNORM_BLOCK, false, code_astc8_readback, sizeof(code_astc8_readback), true},
};

static VkResult
quasar_bc_pipeline(struct radv_device *device, unsigned program, unsigned codec,
                    VkPipelineLayout *layout, VkPipeline *pipeline)
{
   const struct quasar_texture_pipeline_key key = {RADV_META_OBJECT_KEY_QUASAR, program, codec};
   VkDescriptorSetLayoutBinding bindings[3] = {0};
   const unsigned binding_count = programs[program].split ? 3 : 2;
   for (unsigned i = 0; i < binding_count; ++i) {
      bindings[i].binding = i;
      bindings[i].descriptorType = i ? VK_DESCRIPTOR_TYPE_STORAGE_IMAGE : VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE;
      bindings[i].descriptorCount = 1;
      bindings[i].stageFlags = VK_SHADER_STAGE_COMPUTE_BIT;
   }
   VkDescriptorSetLayoutCreateInfo descriptors = {
      .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO,
      .flags = VK_DESCRIPTOR_SET_LAYOUT_CREATE_PUSH_DESCRIPTOR_BIT,
      .bindingCount = binding_count, .pBindings = bindings,
   };
   VkPushConstantRange range = {VK_SHADER_STAGE_COMPUTE_BIT, 0, 64};
   VkResult result = vk_meta_get_pipeline_layout(&device->vk, &device->meta_state.device,
      &descriptors, &range, &key, sizeof(key), layout);
   if (result != VK_SUCCESS)
      return result;
   *pipeline = vk_meta_lookup_pipeline(&device->meta_state.device, &key, sizeof(key));
   if (*pipeline)
      return VK_SUCCESS;
   mtx_lock(&device->meta_state.mtx);
   *pipeline = vk_meta_lookup_pipeline(&device->meta_state.device, &key, sizeof(key));
   if (*pipeline) {
      mtx_unlock(&device->meta_state.mtx);
      return VK_SUCCESS;
   }
   const struct vk_device_dispatch_table *dispatch = &device->vk.dispatch_table;
   VkShaderModuleCreateInfo source = {
      .sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO,
      .codeSize = programs[program].bytes, .pCode = programs[program].code,
   };
   VkShaderModule module;
   result = dispatch->CreateShaderModule(radv_device_to_handle(device), &source, &device->meta_state.alloc, &module);
   if (result != VK_SUCCESS) {
      mtx_unlock(&device->meta_state.mtx);
      return result;
   }
   VkSpecializationMapEntry map = {0, 0, sizeof(codec)};
   VkSpecializationInfo specialization = {1, &map, sizeof(codec), &codec};
   VkComputePipelineCreateInfo create = {
      .sType = VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO,
      .stage = {.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,
                .stage = VK_SHADER_STAGE_COMPUTE_BIT, .module = module, .pName = "main",
                .pSpecializationInfo = &specialization},
      .layout = *layout,
   };
   QUASAR_CPU_BEGIN();
   result = vk_meta_create_compute_pipeline(&device->vk, &device->meta_state.device, &create, &key, sizeof(key), pipeline);
   QUASAR_CPU_END(QUASAR_CPU_COMPILE);
   dispatch->DestroyShaderModule(radv_device_to_handle(device), module, &device->meta_state.alloc);
   mtx_unlock(&device->meta_state.mtx);
   return result;
}

static void
quasar_bc_view(struct radv_image_view *view, struct radv_device *device, struct radv_image *image,
               const VkImageSubresourceLayers *region, VkFormat format, unsigned destination_plane)
{
   VkImageViewUsage2CreateInfoKHR usage = {
      .sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_USAGE_2_CREATE_INFO_KHR,
      .usage = destination_plane ? VK_IMAGE_USAGE_2_STORAGE_BIT_KHR : VK_IMAGE_USAGE_2_SAMPLED_BIT_KHR,
   };
   VkImageViewCreateInfo create = {
      .sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO, .pNext = &usage,
      .flags = VK_IMAGE_VIEW_CREATE_DRIVER_INTERNAL_BIT_MESA,
      .image = radv_image_to_handle(image), .format = format,
      .viewType = image->vk.image_type == VK_IMAGE_TYPE_3D ? VK_IMAGE_VIEW_TYPE_3D : VK_IMAGE_VIEW_TYPE_2D_ARRAY,
      .subresourceRange = {
         .aspectMask = destination_plane >= 3 ? VK_IMAGE_ASPECT_COLOR_BIT :
                       destination_plane == 2 ? VK_IMAGE_ASPECT_PLANE_2_BIT :
                       destination_plane == 1 ? VK_IMAGE_ASPECT_PLANE_1_BIT : VK_IMAGE_ASPECT_COLOR_BIT,
         .baseMipLevel = region->mipLevel, .levelCount = 1,
         .layerCount = region->baseArrayLayer + vk_image_subresource_layer_count(&image->vk, region),
      },
   };
   const struct radv_image_view_extra_create_info extra = {
      .override_plane = destination_plane >= 3, .plane_id = destination_plane,
   };
   radv_image_view_init(view, device, &create, &extra);
}

static void
quasar_bc_record(struct radv_cmd_buffer *cmd_buffer, struct radv_image *image,
                 const VkImageSubresourceLayers *subresource, VkOffset3D offset, VkExtent3D extent,
                 uint64_t address, uint32_t row_blocks, uint32_t slice_blocks, unsigned codec, unsigned plane)
{
   QUASAR_CPU_BEGIN();
   struct radv_device *device = radv_cmd_buffer_device(cmd_buffer);
   VkFormat carrier = image->planes[1].format;
   bool volume = image->vk.image_type == VK_IMAGE_TYPE_3D;
   bool compressed = vk_format_is_compressed(carrier);
   VkFormat target = vk_format_srgb_to_linear(carrier);
   if (target == VK_FORMAT_EAC_R11_SNORM_BLOCK) target = VK_FORMAT_EAC_R11_UNORM_BLOCK;
   if (target == VK_FORMAT_EAC_R11G11_SNORM_BLOCK) target = VK_FORMAT_EAC_R11G11_UNORM_BLOCK;
   unsigned program = 0;
   while (program < ARRAY_SIZE(programs) &&
          (programs[program].target != target || programs[program].volume != volume ||
           programs[program].buffer != (address != 0) ||
           programs[program].split != (bool)(image->xclipse_bc6h_split || image->xclipse_bc6h_dual_split) ||
           programs[program].bc4 != (codec == 0 && target == VK_FORMAT_BC3_UNORM_BLOCK) ||
           programs[program].bc7_astc4 != (codec == 6 && target == VK_FORMAT_ASTC_4x4_UNORM_BLOCK)))
      ++program;
   if (program == ARRAY_SIZE(programs)) {
      vk_command_buffer_set_error(&cmd_buffer->vk, VK_ERROR_FORMAT_NOT_SUPPORTED);
      return;
   }
   VkPipelineLayout pipeline_layout; VkPipeline pipeline;
   VkResult result = quasar_bc_pipeline(device, program, codec, &pipeline_layout, &pipeline);
   if (result != VK_SUCCESS) {
      vk_command_buffer_set_error(&cmd_buffer->vk, result);
      return;
   }
   offset = vk_image_sanitize_offset(&image->vk, offset);
   extent = vk_image_sanitize_extent(&image->vk, extent);
   const bool astc8 = target == VK_FORMAT_ASTC_8x8_UNORM_BLOCK || target == VK_FORMAT_ASTC_12x12_UNORM_BLOCK;
   const unsigned astc_block = vk_format_get_blockwidth(carrier);
   const VkExtent3D level_extent = vk_image_mip_level_extent(&image->vk, subresource->mipLevel);
   const VkOffset3D upload_offset = offset;
   const VkExtent3D upload_extent = extent;
   if (astc8) {
      const uint32_t end_x = MIN2(DIV_ROUND_UP(offset.x + extent.width, astc_block) * astc_block, level_extent.width);
      const uint32_t end_y = MIN2(DIV_ROUND_UP(offset.y + extent.height, astc_block) * astc_block, level_extent.height);
      offset.x = offset.x / astc_block * astc_block;
      offset.y = offset.y / astc_block * astc_block;
      extent.width = end_x - offset.x; extent.height = end_y - offset.y;
   }
   unsigned layers = volume ? extent.depth : vk_image_subresource_layer_count(&image->vk, subresource);
   struct radv_image_view views[3];
   VkFormat block_format = vk_format_get_blocksize(image->vk.format) == 8 ? VK_FORMAT_R32G32_UINT : VK_FORMAT_R32G32B32A32_UINT;
   VkFormat write_format = compressed ? (vk_format_get_blocksize(carrier) == 8 ?
      VK_FORMAT_R32G32_UINT : VK_FORMAT_R32G32B32A32_UINT) :
      target == VK_FORMAT_E5B9G9R9_UFLOAT_PACK32 ? VK_FORMAT_R32_UINT : target;
   if (address && astc8)
      quasar_bc_view(&views[0], device, image, subresource, target, true);
   else if (!address)
      quasar_bc_view(&views[0], device, image, subresource, block_format, false);
   quasar_bc_view(&views[1], device, image, subresource, write_format, plane);
   const bool split = image->xclipse_bc6h_split || image->xclipse_bc6h_dual_split;
   const unsigned descriptor_count = split ? 3 : 2;
   if (split)
      quasar_bc_view(&views[2], device, image, subresource, VK_FORMAT_R16_SFLOAT, plane + 1);
   VkDescriptorImageInfo images[3] = {0};
   VkDescriptorGetInfoEXT descriptors[3] = {0};
   for (unsigned i = 0; i < descriptor_count; ++i) {
      images[i].imageView = (i || !address || astc8) ? radv_image_view_to_handle(&views[i]) : VK_NULL_HANDLE;
      images[i].imageLayout = VK_IMAGE_LAYOUT_GENERAL;
      descriptors[i].sType = VK_STRUCTURE_TYPE_DESCRIPTOR_GET_INFO_EXT;
      descriptors[i].type = i ? VK_DESCRIPTOR_TYPE_STORAGE_IMAGE : VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE;
      if (i) descriptors[i].data.pStorageImage = &images[i];
      else descriptors[i].data.pSampledImage = &images[i];
   }
   radv_meta_bind_descriptors(cmd_buffer, VK_PIPELINE_BIND_POINT_COMPUTE, pipeline_layout, descriptor_count, descriptors);
   radv_meta_bind_compute_pipeline(cmd_buffer, pipeline);
   uint32_t arguments[16] = {offset.x, offset.y, volume ? (uint32_t)offset.z : subresource->baseArrayLayer,
      codec, image->vk.image_type, extent.width, extent.height, astc8 ? level_extent.width : 0,
      astc8 ? level_extent.height : address, address >> 32, row_blocks, slice_blocks};
   if (astc8 && address) {
      arguments[5] = upload_extent.width;
      arguments[6] = upload_extent.height;
      arguments[7] = level_extent.width;
      arguments[8] = level_extent.height;
      arguments[9] = address;
      arguments[10] = address >> 32;
      arguments[11] = row_blocks;
      arguments[12] = slice_blocks;
      arguments[13] = upload_offset.x;
      arguments[14] = upload_offset.y;
   }
   radv_meta_push_constants(cmd_buffer, pipeline_layout, VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(arguments), arguments);
   const unsigned tile = astc8 ? astc_block : !compressed && codec < 4 ? 16 : 32;
   const struct radv_dispatch_info dispatch = {.blocks = {DIV_ROUND_UP(extent.width, tile), DIV_ROUND_UP(extent.height, tile), layers}};
   if (astc8)
      cmd_buffer->state.flush_bits |= AC_BARRIER_SYNC_CS | AC_BARRIER_INV_VMEM | AC_BARRIER_INV_L2 |
         radv_src_access_flush(cmd_buffer, VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT,
                               VK_ACCESS_2_SHADER_WRITE_BIT, 0, image, NULL);
   ++cmd_buffer->state.bc_decode_active;
   radv_compute_dispatch(cmd_buffer, &dispatch);
   --cmd_buffer->state.bc_decode_active;
   if (!address || astc8) radv_image_view_finish(&views[0]);
   radv_image_view_finish(&views[1]);
   if (split) radv_image_view_finish(&views[2]);
   QUASAR_CPU_END(QUASAR_CPU_DECODE);
}

void
quasar_meta_decode_bc(struct radv_cmd_buffer *cmd_buffer, struct radv_image *image, VkImageLayout layout,
                      const VkImageSubresourceLayers *subresource, VkOffset3D offset, VkExtent3D extent)
{
   (void)layout;
   quasar_bc_record(cmd_buffer, image, subresource, offset, extent, 0, 0, 0,
                    quasar_bc_codec(image->vk.format), 1);
   if (image->xclipse_bc6h_dual)
      quasar_bc_record(cmd_buffer, image, subresource, offset, extent, 0, 0, 0,
                       quasar_bc_codec(quasar_bc6h_other_format(image->vk.format)), image->xclipse_bc6h_dual_split ? 3 : 2);
}

void
quasar_meta_decode_bc_buffer(struct radv_cmd_buffer *cmd_buffer, struct radv_image *image, VkImageLayout layout,
   const VkImageSubresourceLayers *subresource, VkOffset3D offset, VkExtent3D extent,
   uint64_t address, uint32_t row_texels, uint32_t height_texels)
{
   (void)layout;
   uint32_t row = DIV_ROUND_UP(row_texels, 4);
   uint32_t slice = row * DIV_ROUND_UP(height_texels, 4);
   quasar_bc_record(cmd_buffer, image, subresource, offset, extent, address, row, slice,
                    quasar_bc_codec(image->vk.format), 1);
   if (image->xclipse_bc6h_dual)
      quasar_bc_record(cmd_buffer, image, subresource, offset, extent, address, row, slice,
                       quasar_bc_codec(quasar_bc6h_other_format(image->vk.format)), image->xclipse_bc6h_dual_split ? 3 : 2);
}

void
quasar_meta_finish_bc_upload(struct radv_cmd_buffer *cmd_buffer, struct radv_image *image, uint32_t regions)
{
   (void)regions;
   cmd_buffer->state.flush_bits |= radv_src_access_flush(cmd_buffer, VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT,
      VK_ACCESS_2_SHADER_WRITE_BIT, 0, image, NULL);
   cmd_buffer->state.bc_decode_pending = true;
}

bool
quasar_meta_upload_bc_region(struct radv_cmd_buffer *cmd_buffer, struct radv_image *image,
                             const VkDeviceMemoryImageCopyKHR *region, VkAddressCopyFlagsKHR flags,
                             quasar_bc_raw_copy copy)
{
   const struct radv_physical_device *pdev = radv_device_physical(radv_cmd_buffer_device(cmd_buffer));
   if (cmd_buffer->qf == RADV_QUEUE_TRANSFER || !pdev->emulate_bc ||
       quasar_bc_decoded_format(image->vk.format) == VK_FORMAT_UNDEFINED)
      return false;
   if (cmd_buffer->state.bc_decode_pending)
      cmd_buffer->state.flush_bits |= AC_BARRIER_SYNC_CS;
   ++cmd_buffer->state.bc_decode_active;
   if (image->xclipse_bc_alias || image->xclipse_bc7_astc_only) {
      const VkExtent3D extent = vk_image_sanitize_extent(&image->vk, region->imageExtent);
      quasar_meta_decode_bc_buffer(cmd_buffer, image, region->imageLayout, &region->imageSubresource,
         region->imageOffset, extent, region->addressRange.address,
         region->addressRowLength ? region->addressRowLength : extent.width,
         region->addressImageHeight ? region->addressImageHeight : extent.height);
   } else {
      copy(cmd_buffer, flags, image, region, true);
      enum ac_barrier_flags dependency = AC_BARRIER_SYNC_CS | AC_BARRIER_SYNC_PS;
      dependency |= radv_src_access_flush(cmd_buffer, VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT,
         VK_ACCESS_2_TRANSFER_WRITE_BIT, 0, image, NULL);
      dependency |= radv_dst_access_flush(cmd_buffer, VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT,
         VK_ACCESS_2_TRANSFER_READ_BIT, 0, image, NULL);
      cmd_buffer->state.flush_bits |= dependency;
      quasar_meta_decode_bc(cmd_buffer, image, region->imageLayout, &region->imageSubresource,
                            region->imageOffset, region->imageExtent);
   }
   quasar_meta_finish_bc_upload(cmd_buffer, image, 1);
   --cmd_buffer->state.bc_decode_active;
   return true;
}

void
quasar_meta_resolve_bc_upload(struct radv_cmd_buffer *cmd_buffer)
{
   if (cmd_buffer->state.bc_decode_pending && cmd_buffer->state.bc_decode_active == 0) {
      const enum ac_barrier_flags visibility = AC_BARRIER_WB_L2 | AC_BARRIER_INV_L2 | AC_BARRIER_INV_VMEM;
      cmd_buffer->state.flush_bits |= visibility | AC_BARRIER_SYNC_CS;
      cmd_buffer->state.bc_decode_pending = false;
   }
}

/* A lossy BC7 mode-6 readback is necessary once the original blocks are gone.
 * Copying complete ASTC tiles between two compact images bypasses this path. */
void
quasar_meta_readback_bc7(struct radv_cmd_buffer *cmd_buffer, struct radv_image *image,
                       const VkDeviceMemoryImageCopyKHR *region)
{
   struct radv_device *device = radv_cmd_buffer_device(cmd_buffer);
   VkPipelineLayout layout; VkPipeline pipeline;
   VkResult result = quasar_bc_pipeline(device, ARRAY_SIZE(programs) - 1, 6, &layout, &pipeline);
   if (result != VK_SUCCESS) {
      vk_command_buffer_set_error(&cmd_buffer->vk, result);
      return;
   }
   struct radv_image_view view;
   quasar_bc_view(&view, device, image, &region->imageSubresource, vk_format_srgb_to_linear(image->planes[1].format), true);
   VkDescriptorImageInfo info = {.imageView = radv_image_view_to_handle(&view), .imageLayout = VK_IMAGE_LAYOUT_GENERAL};
   VkDescriptorGetInfoEXT descriptor = {.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_GET_INFO_EXT,
      .type = VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, .data.pSampledImage = &info};
   radv_meta_bind_descriptors(cmd_buffer, VK_PIPELINE_BIND_POINT_COMPUTE, layout, 1, &descriptor);
   radv_meta_bind_compute_pipeline(cmd_buffer, pipeline);
   const VkExtent3D extent = vk_image_sanitize_extent(&image->vk, region->imageExtent);
   const VkExtent3D level = vk_image_mip_level_extent(&image->vk, region->imageSubresource.mipLevel);
   const uint32_t row = DIV_ROUND_UP(region->addressRowLength ? region->addressRowLength : extent.width, 4);
   const uint32_t height = DIV_ROUND_UP(region->addressImageHeight ? region->addressImageHeight : extent.height, 4);
   const uint32_t args[16] = {region->imageOffset.x, region->imageOffset.y, region->imageSubresource.baseArrayLayer,
      6, image->vk.image_type, extent.width, extent.height, level.width, level.height,
      region->addressRange.address, region->addressRange.address >> 32, row, row * height};
   cmd_buffer->state.flush_bits |= AC_BARRIER_SYNC_CS | AC_BARRIER_WB_L2 | AC_BARRIER_INV_L2 | AC_BARRIER_INV_VMEM;
   radv_meta_push_constants(cmd_buffer, layout, VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(args), args);
   const struct radv_dispatch_info dispatch = {.blocks = {DIV_ROUND_UP(extent.width, 32), DIV_ROUND_UP(extent.height, 32),
      vk_image_subresource_layer_count(&image->vk, &region->imageSubresource)}};
   ++cmd_buffer->state.bc_decode_active;
   radv_compute_dispatch(cmd_buffer, &dispatch);
   --cmd_buffer->state.bc_decode_active;
   cmd_buffer->state.flush_bits |= AC_BARRIER_SYNC_CS | AC_BARRIER_WB_L2 | AC_BARRIER_INV_L2 | AC_BARRIER_INV_VMEM;
   radv_image_view_finish(&view);
}
