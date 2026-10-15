#include "radv_formats.h"
#include "radv_meta.h"
#include "radv_cp_dma.h"
#include "vk_format.h"

static const uint32_t pvrtc1_decoder_spv[] = {
#include "pvrtc1_decoder_spv.h"
};

static VkResult
pvrtc1_pipeline(struct radv_device *device, VkPipeline *pipeline, VkPipelineLayout *layout)
{
   const enum radv_meta_object_key_type key = RADV_META_OBJECT_KEY_PVRTC1_DECODE;
   const VkDescriptorSetLayoutBinding bindings[] = {
      {.binding = 0, .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, .descriptorCount = 1,
       .stageFlags = VK_SHADER_STAGE_COMPUTE_BIT},
      {.binding = 1, .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, .descriptorCount = 1,
       .stageFlags = VK_SHADER_STAGE_COMPUTE_BIT},
   };
   const VkDescriptorSetLayoutCreateInfo desc = {
      .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO,
      .flags = VK_DESCRIPTOR_SET_LAYOUT_CREATE_PUSH_DESCRIPTOR_BIT,
      .bindingCount = ARRAY_SIZE(bindings), .pBindings = bindings,
   };
   const VkPushConstantRange push = {.stageFlags = VK_SHADER_STAGE_COMPUTE_BIT, .size = 20};
   VkResult result = vk_meta_get_pipeline_layout(&device->vk, &device->meta_state.device, &desc, &push,
                                               &key, sizeof(key), layout);
   if (result != VK_SUCCESS)
      return result;
   *pipeline = vk_meta_lookup_pipeline(&device->meta_state.device, &key, sizeof(key));
   if (*pipeline != VK_NULL_HANDLE)
      return VK_SUCCESS;
   const struct vk_device_dispatch_table *disp = &device->vk.dispatch_table;
   VkShaderModule module;
   const VkShaderModuleCreateInfo module_info = {
      .sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO,
      .codeSize = sizeof(pvrtc1_decoder_spv), .pCode = pvrtc1_decoder_spv,
   };
   result = disp->CreateShaderModule(radv_device_to_handle(device), &module_info, &device->meta_state.alloc, &module);
   if (result != VK_SUCCESS)
      return result;
   const VkComputePipelineCreateInfo info = {
      .sType = VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO,
      .stage = {.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,
                .stage = VK_SHADER_STAGE_COMPUTE_BIT, .module = module, .pName = "main"},
      .layout = *layout,
   };
   result = vk_meta_create_compute_pipeline(&device->vk, &device->meta_state.device, &info, &key, sizeof(key), pipeline);
   disp->DestroyShaderModule(radv_device_to_handle(device), module, &device->meta_state.alloc);
   return result;
}

static uint64_t
pvrtc1_shadow_va(const struct radv_image *image, unsigned mip, unsigned layer)
{
   return image->bindings[0].addr + image->pvrtc_mip_offsets[mip] + layer * image->pvrtc_layer_stride;
}

void
radv_meta_decode_pvrtc1(struct radv_cmd_buffer *cmd_buffer, struct radv_image *image,
                        const VkImageSubresourceLayers *subresource)
{
   struct radv_device *device = radv_cmd_buffer_device(cmd_buffer);
   if (cmd_buffer->qf == RADV_QUEUE_TRANSFER) {
      vk_command_buffer_set_error(&cmd_buffer->vk, VK_ERROR_FORMAT_NOT_SUPPORTED);
      return;
   }
   VkPipeline pipeline;
   VkPipelineLayout layout;
   const VkResult result = pvrtc1_pipeline(device, &pipeline, &layout);
   if (result != VK_SUCCESS) {
      vk_command_buffer_set_error(&cmd_buffer->vk, result);
      return;
   }
   radv_cp_dma_wait_for_idle(cmd_buffer);
   cmd_buffer->state.flush_bits |= AC_BARRIER_SYNC_CS | AC_BARRIER_INV_VMEM |
                                   AC_BARRIER_INV_SMEM | AC_BARRIER_WB_L2 | AC_BARRIER_INV_L2;
   const unsigned mip = subresource->mipLevel;
   const unsigned width = u_minify(image->vk.extent.width, mip);
   const unsigned height = u_minify(image->vk.extent.height, mip);
   const unsigned ww = vk_format_get_blockwidth(image->vk.format);
   const unsigned nx = MAX2(DIV_ROUND_UP(width, ww), 2);
   const unsigned ny = MAX2(DIV_ROUND_UP(height, 4), 2);
   const unsigned layers = vk_image_subresource_layer_count(&image->vk, subresource);
   radv_cs_add_buffer(device->ws, cmd_buffer->cs->b, image->bindings[0].bo);
   for (unsigned l = 0; l < layers; ++l) {
      const unsigned layer = subresource->baseArrayLayer + l;
      const VkImageViewUsage2CreateInfoKHR usage = {
         .sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_USAGE_2_CREATE_INFO_KHR,
         .usage = VK_IMAGE_USAGE_2_STORAGE_BIT_KHR,
      };
      struct radv_image_view view;
      radv_image_view_init(&view, device, &(VkImageViewCreateInfo){
         .sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO, .pNext = &usage,
         .flags = VK_IMAGE_VIEW_CREATE_DRIVER_INTERNAL_BIT_MESA,
         .image = radv_image_to_handle(image), .viewType = VK_IMAGE_VIEW_TYPE_2D,
         .format = VK_FORMAT_R8G8B8A8_UNORM,
         .subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, mip, 1, layer, 1},
      }, NULL);
      const VkDescriptorAddressInfoEXT input = {
         .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_ADDRESS_INFO_EXT,
         .address = pvrtc1_shadow_va(image, mip, layer), .range = (uint64_t)nx * ny * 8,
      };
      const VkDescriptorImageInfo output = {
         .imageView = radv_image_view_to_handle(&view), .imageLayout = VK_IMAGE_LAYOUT_GENERAL,
      };
      const VkDescriptorGetInfoEXT descriptors[] = {
         {.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_GET_INFO_EXT, .type = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,
          .data.pStorageBuffer = &input},
         {.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_GET_INFO_EXT, .type = VK_DESCRIPTOR_TYPE_STORAGE_IMAGE,
          .data.pStorageImage = &output},
      };
      radv_meta_bind_descriptors(cmd_buffer, VK_PIPELINE_BIND_POINT_COMPUTE, layout,
                                 ARRAY_SIZE(descriptors), descriptors);
      radv_meta_bind_compute_pipeline(cmd_buffer, pipeline);
      const uint32_t constants[] = {nx, ny, width, height, ww == 8 ? 2 : 4};
      radv_meta_push_constants(cmd_buffer, layout, VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(constants), constants);
      const struct radv_dispatch_info dispatch = {
         .blocks = {DIV_ROUND_UP(width, 8), DIV_ROUND_UP(height, 8), 1},
      };
      radv_compute_dispatch(cmd_buffer, &dispatch);
      radv_image_view_finish(&view);
   }
   cmd_buffer->state.flush_bits |= AC_BARRIER_SYNC_CS | AC_BARRIER_INV_VMEM |
                                   AC_BARRIER_INV_SMEM | AC_BARRIER_WB_L2 | AC_BARRIER_INV_L2 |
      radv_src_access_flush(cmd_buffer, VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT,
                             VK_ACCESS_2_SHADER_WRITE_BIT, 0, image, NULL);
}

void
radv_meta_copy_pvrtc1_memory(struct radv_cmd_buffer *cmd_buffer, struct radv_image *image,
                             const VkDeviceMemoryImageCopyKHR *region, VkAddressCopyFlagsKHR flags,
                             bool to_image)
{
   const unsigned mip = region->imageSubresource.mipLevel;
   const unsigned width = u_minify(image->vk.extent.width, mip);
   const unsigned height = u_minify(image->vk.extent.height, mip);
   const unsigned ww = vk_format_get_blockwidth(image->vk.format);
   const unsigned nx = MAX2(DIV_ROUND_UP(width, ww), 2);
   const unsigned ny = MAX2(DIV_ROUND_UP(height, 4), 2);
   const unsigned x = region->imageOffset.x / ww;
   const unsigned y = region->imageOffset.y / 4;
   const unsigned cols = region->imageOffset.x == 0 && region->imageExtent.width == width
                            ? nx : DIV_ROUND_UP(region->imageExtent.width, ww);
   const unsigned rows = region->imageOffset.y == 0 && region->imageExtent.height == height
                            ? ny : DIV_ROUND_UP(region->imageExtent.height, 4);
   const uint64_t row_pitch = (uint64_t)(region->addressRowLength ?
      MAX2(DIV_ROUND_UP(region->addressRowLength, ww), cols) : cols) * 8;
   const uint64_t layer_pitch = row_pitch * (region->addressImageHeight ?
      MAX2(DIV_ROUND_UP(region->addressImageHeight, 4), rows) : rows);
   const unsigned layers = vk_image_subresource_layer_count(&image->vk, &region->imageSubresource);
   const VkAddressCopyFlagsKHR image_flags = radv_get_copy_flags_from_bo(image->bindings[0].bo);
   if (x + cols > nx || y + rows > ny) {
      vk_command_buffer_set_error(&cmd_buffer->vk, VK_ERROR_FORMAT_NOT_SUPPORTED);
      return;
   }
   const uint64_t required = (uint64_t)(layers - 1) * layer_pitch + (rows - 1) * row_pitch + cols * 8;
   if (required > region->addressRange.size) {
      vk_command_buffer_set_error(&cmd_buffer->vk, VK_ERROR_FORMAT_NOT_SUPPORTED);
      return;
   }
   for (unsigned l = 0; l < layers; ++l) {
      const uint64_t shadow = pvrtc1_shadow_va(image, mip, region->imageSubresource.baseArrayLayer + l);
      for (unsigned row = 0; row < rows; ++row) {
         const uint64_t memory = region->addressRange.address + l * layer_pitch + row * row_pitch;
         const uint64_t address = shadow + ((uint64_t)(y + row) * nx + x) * 8;
         radv_copy_memory(cmd_buffer, to_image ? memory : address, to_image ? address : memory,
                            cols * 8, to_image ? flags : image_flags, to_image ? image_flags : flags);
      }
   }
   if (to_image)
      radv_meta_decode_pvrtc1(cmd_buffer, image, &region->imageSubresource);
}
