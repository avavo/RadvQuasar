/*
 * Copyright © 2025 Valve Corporation
 *
 * SPDX-License-Identifier: MIT
 */

#include "radv_device.h"
#include "radv_formats.h"
#include "radv_entrypoints.h"
#include "quasar_diagnostics.h"
#include "radv_image.h"
#include "radv_physical_device.h"

static uint32_t
radv_get_texel_scale(VkFormat format, const VkImageSubresourceLayers *subresource)
{
   if (subresource->aspectMask == VK_IMAGE_ASPECT_STENCIL_BIT) {
      format = vk_format_stencil_only(format);
   } else if (subresource->aspectMask == VK_IMAGE_ASPECT_DEPTH_BIT) {
      format = vk_format_depth_only(format);
   }

   return vk_format_get_blocksize(format);
}

static const struct ac_surface_copy_region
radv_get_surface_copy_region(struct radv_device *device, const struct radv_image *image, const void *host_ptr,
                             uint32_t memory_row_length, uint32_t memory_image_height,
                             const VkImageSubresourceLayers *subresource, VkOffset3D image_offset,
                             VkExtent3D image_extent, VkHostImageCopyFlags flags)
{
   const void *surf_ptr = image->bindings[0].host_ptr;
   const uint32_t texel_scale = radv_get_texel_scale(image->vk.format, subresource);
   const VkOffset3D img_offset_el = vk_image_offset_to_elements(&image->vk, image_offset);
   const VkExtent3D img_extent_el = vk_image_extent_to_elements(&image->vk, image_extent);
   const VkExtent3D memory_extent = {
      .width = memory_row_length ? memory_row_length : image_extent.width,
      .height = memory_image_height ? memory_image_height : image_extent.height,
   };
   const VkExtent3D memory_extent_el = vk_image_extent_to_elements(&image->vk, memory_extent);
   const uint32_t mem_row_pitch = memory_extent_el.width;
   const uint32_t mem_slice_pitch = memory_extent_el.height * mem_row_pitch;

   const struct ac_surface_copy_region surf_copy_region = {
      .surf_ptr = surf_ptr,
      .host_ptr = host_ptr,
      .offset =
         {
            .x = img_offset_el.x,
            .y = img_offset_el.y,
            .z = img_offset_el.z,
         },
      .extent =
         {
            .width = img_extent_el.width,
            .height = img_extent_el.height,
            .depth = img_extent_el.depth,
         },
      .level = subresource->mipLevel,
      .base_layer = subresource->baseArrayLayer,
      .num_layers = vk_image_subresource_layer_count(&image->vk, subresource),
      .mem_row_pitch = mem_row_pitch * texel_scale,
      .mem_slice_pitch = mem_slice_pitch * texel_scale,
      .is_stencil_only = subresource->aspectMask == VK_IMAGE_ASPECT_STENCIL_BIT,
      .memcpy = !!(flags & VK_HOST_IMAGE_COPY_MEMCPY_BIT),
   };

   return surf_copy_region;
}

static void
radv_host_copy_rgb8(struct radv_device *device, struct radv_image *image, void *host_ptr,
                    uint32_t row_length, uint32_t image_height, const VkImageSubresourceLayers *subresource,
                    VkOffset3D offset, VkExtent3D extent, bool to_image)
{
   const struct radv_physical_device *pdev = radv_device_physical(device);
   const struct ac_surf_info info = radv_get_ac_surf_info(device, image);
   const unsigned component_bytes = radv_xclipse_rgb_component_bytes(image->vk.format);
   const unsigned application_bytes = 3 * component_bytes;
   const uint64_t row_stride = (uint64_t)(row_length ? row_length : extent.width) * application_bytes;
   const uint64_t layer_stride = (image_height ? image_height : extent.height) * row_stride;
   uint8_t *surface = image->bindings[0].host_ptr;
   uint8_t *host = host_ptr;
   for (uint32_t layer = 0; layer < vk_image_subresource_layer_count(&image->vk, subresource); ++layer) {
      for (uint32_t y = 0; y < extent.height; ++y) {
         for (uint32_t x = 0; x < extent.width; ++x) {
            const uint64_t address = ac_surface_addr_from_coord(pdev->addrlib, &pdev->info,
               &image->planes[0].surface, &info, subresource->mipLevel, offset.x + x, offset.y + y,
               subresource->baseArrayLayer + layer, false);
            uint8_t *texel = host + layer * layer_stride + y * row_stride + x * application_bytes;
            if (to_image) {
               memcpy(surface + address, texel, application_bytes);
               memset(surface + address + application_bytes, 0xff, component_bytes);
            } else {
               memcpy(texel, surface + address, application_bytes);
            }
         }
      }
   }
}

VKAPI_ATTR VkResult VKAPI_CALL
radv_CopyImageToMemory(VkDevice _device, const VkCopyImageToMemoryInfo *pCopyImageToMemoryInfo)
{
   VK_FROM_HANDLE(radv_device, device, _device);
   VK_FROM_HANDLE(radv_image, image, pCopyImageToMemoryInfo->srcImage);
   const struct radv_physical_device *pdev = radv_device_physical(device);
   const struct radeon_surf *surf = &image->planes[0].surface;
   const void *surf_ptr = image->bindings[0].host_ptr;
   const struct ac_surf_info surf_info = radv_get_ac_surf_info(device, image);

   if (!surf_ptr)
      return VK_ERROR_MEMORY_MAP_FAILED;

   for (uint32_t i = 0; i < pCopyImageToMemoryInfo->regionCount; i++) {
      const VkImageToMemoryCopy *copy = &pCopyImageToMemoryInfo->pRegions[i];

      if (radv_xclipse_rgb_image(pdev, &image->vk) && !(pCopyImageToMemoryInfo->flags & VK_HOST_IMAGE_COPY_MEMCPY_BIT)) {
         radv_host_copy_rgb8(device, image, copy->pHostPointer, copy->memoryRowLength, copy->memoryImageHeight,
                            &copy->imageSubresource, copy->imageOffset, copy->imageExtent, false);
         continue;
      }

      const struct ac_surface_copy_region surf_copy_region = radv_get_surface_copy_region(
         device, image, copy->pHostPointer, copy->memoryRowLength, copy->memoryImageHeight, &copy->imageSubresource,
         copy->imageOffset, copy->imageExtent, pCopyImageToMemoryInfo->flags);

      if (!ac_surface_copy_surface_to_mem(pdev->addrlib, &pdev->info, surf, &surf_info, &surf_copy_region))
         return VK_ERROR_INITIALIZATION_FAILED;
   }

   return VK_SUCCESS;
}

VKAPI_ATTR VkResult VKAPI_CALL
radv_CopyMemoryToImage(VkDevice _device, const VkCopyMemoryToImageInfo *pCopyMemoryToImageInfo)
{
   VK_FROM_HANDLE(radv_device, device, _device);
   VK_FROM_HANDLE(radv_image, image, pCopyMemoryToImageInfo->dstImage);
   const struct radv_physical_device *pdev = radv_device_physical(device);
   const struct radeon_surf *surf = &image->planes[0].surface;
   const void *surf_ptr = image->bindings[0].host_ptr;
   const struct ac_surf_info surf_info = radv_get_ac_surf_info(device, image);

   if (!surf_ptr)
      return VK_ERROR_MEMORY_MAP_FAILED;

   for (uint32_t i = 0; i < pCopyMemoryToImageInfo->regionCount; i++) {
      const VkMemoryToImageCopy *copy = &pCopyMemoryToImageInfo->pRegions[i];

      if (radv_xclipse_rgb_image(pdev, &image->vk) && !(pCopyMemoryToImageInfo->flags & VK_HOST_IMAGE_COPY_MEMCPY_BIT)) {
         radv_host_copy_rgb8(device, image, (void *)copy->pHostPointer, copy->memoryRowLength, copy->memoryImageHeight,
                            &copy->imageSubresource, copy->imageOffset, copy->imageExtent, true);
         continue;
      }

      const struct ac_surface_copy_region surf_copy_region = radv_get_surface_copy_region(
         device, image, copy->pHostPointer, copy->memoryRowLength, copy->memoryImageHeight, &copy->imageSubresource,
         copy->imageOffset, copy->imageExtent, pCopyMemoryToImageInfo->flags);

      if (!ac_surface_copy_mem_to_surface(pdev->addrlib, &pdev->info, surf, &surf_info, &surf_copy_region))
         return VK_ERROR_INITIALIZATION_FAILED;
   }

   radv_xclipse_rgb96_host_refresh(device, image);
   return VK_SUCCESS;
}

VKAPI_ATTR VkResult VKAPI_CALL
radv_CopyImageToImage(VkDevice _device, const VkCopyImageToImageInfo *pCopyImageToImageInfo)
{
   VkResult result = VK_SUCCESS;

   for (uint32_t i = 0; i < pCopyImageToImageInfo->regionCount; i++) {
      const VkImageCopy2 *copy = &pCopyImageToImageInfo->pRegions[i];
      VK_FROM_HANDLE(radv_image, src_image, pCopyImageToImageInfo->srcImage);
      void *host_ptr;

      VkImageSubresourceLayers src_subresource = copy->srcSubresource;
      VkImageSubresourceLayers dst_subresource = copy->dstSubresource;
      u_foreach_bit (b, copy->srcSubresource.aspectMask) {
         src_subresource.aspectMask = BITFIELD_BIT(b);
         dst_subresource.aspectMask = BITFIELD_BIT(b);

         /* TODO: Avoid using a staging buffer for the copy. */
         host_ptr = malloc(src_image->size);
         if (!host_ptr)
            return VK_ERROR_OUT_OF_HOST_MEMORY;

         const VkCopyImageToMemoryInfo image_to_memory = {
            .sType = VK_STRUCTURE_TYPE_COPY_IMAGE_TO_MEMORY_INFO,
            .flags = pCopyImageToImageInfo->flags,
            .srcImage = pCopyImageToImageInfo->srcImage,
            .srcImageLayout = pCopyImageToImageInfo->srcImageLayout,
            .regionCount = 1,
            .pRegions =
               &(VkImageToMemoryCopy){
                  .sType = VK_STRUCTURE_TYPE_IMAGE_TO_MEMORY_COPY,
                  .pHostPointer = host_ptr,
                  .memoryRowLength = 0,
                  .memoryImageHeight = 0,
                  .imageSubresource = src_subresource,
                  .imageOffset = copy->srcOffset,
                  .imageExtent = copy->extent,
               },
         };

         result = radv_CopyImageToMemory(_device, &image_to_memory);
         if (result == VK_SUCCESS) {
            const VkCopyMemoryToImageInfo memory_to_image = {
               .sType = VK_STRUCTURE_TYPE_COPY_MEMORY_TO_IMAGE_INFO,
               .flags = pCopyImageToImageInfo->flags,
               .dstImage = pCopyImageToImageInfo->dstImage,
               .dstImageLayout = pCopyImageToImageInfo->dstImageLayout,
               .regionCount = 1,
               .pRegions =
                  &(VkMemoryToImageCopy){
                     .sType = VK_STRUCTURE_TYPE_MEMORY_TO_IMAGE_COPY,
                     .pHostPointer = host_ptr,
                     .memoryRowLength = 0,
                     .memoryImageHeight = 0,
                     .imageSubresource = dst_subresource,
                     .imageOffset = copy->dstOffset,
                     .imageExtent = copy->extent,
                  },
            };

            result = radv_CopyMemoryToImage(_device, &memory_to_image);
         }

         free(host_ptr);

         if (result != VK_SUCCESS)
            return result;
      }
   }

   return VK_SUCCESS;
}

VKAPI_ATTR VkResult VKAPI_CALL
radv_TransitionImageLayout(VkDevice _device, uint32_t transitionCount,
                           const VkHostImageLayoutTransitionInfo *pTransitions)
{
   /* no-op */
   return VK_SUCCESS;
}
