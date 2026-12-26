#include "quasar_bc_format.h"
/*
 * Copyright © 2016 Intel Corporation
 *
 * SPDX-License-Identifier: MIT
 */

#include "radv_formats.h"
#include "radv_meta.h"
#include "radv_sdma.h"
#include "util/u_atomic.h"
#include "vk_format.h"

#include "quasar_diagnostics.h"
#include "quasar_meta_bc.h"

VkFormat
vk_format_for_size(int bs)
{
   switch (bs) {
   case 1:
      return VK_FORMAT_R8_UINT;
   case 2:
      return VK_FORMAT_R16_UINT;
   case 4:
      return VK_FORMAT_R32_UINT;
   case 8:
      return VK_FORMAT_R32G32_UINT;
   case 12:
      return VK_FORMAT_R32G32B32_UINT;
   case 16:
      return VK_FORMAT_R32G32B32A32_UINT;
   default:
      UNREACHABLE("Invalid format block size");
   }
}

static VkFormat
get_copy_format(struct radv_image *image, const VkImageSubresourceLayers *subres)
{
   VkFormat format = radv_get_aspect_format(image, subres->aspectMask);

   if (radv_xclipse_rgb8_backing_format(image->vk.format) == image->planes[0].format) {
      switch (radv_xclipse_rgb_component_bytes(image->vk.format)) {
      case 1: return VK_FORMAT_R8G8B8A8_UINT;
      case 2: return VK_FORMAT_R16G16B16A16_UINT;
      case 4: return VK_FORMAT_R32G32B32A32_UINT;
      default: UNREACHABLE("Invalid RGB component size");
      }
   }

   if (!radv_dcc_enabled(image, subres->mipLevel) && !(radv_tc_compat_htile_enabled(image, subres->mipLevel)))
      format = vk_format_for_size(vk_format_get_blocksize(format));

   return vk_format_no_srgb(format);
}

struct radv_meta_blit2d_surf
radv_blit_surf_for_image_level_layer(struct radv_image *image, VkImageLayout layout,
                                     const VkImageSubresourceLayers *subres)
{
   VkFormat format = get_copy_format(image, subres);

   return (struct radv_meta_blit2d_surf){
      .format = format,
      .bs = vk_format_get_blocksize(format),
      .level = subres->mipLevel,
      .layer = subres->baseArrayLayer,
      .image = image,
      .aspect_mask = subres->aspectMask,
      .current_layout = layout,
   };
}

static uint64_t
get_transfer_temp_va(struct radv_cmd_buffer *cmd_buffer)
{
   struct radv_device *const device = radv_cmd_buffer_device(cmd_buffer);
   const struct radv_physical_device *const pdev = radv_device_physical(device);
   const uint32_t pad = pdev->info.sdma_ip_version < SDMA_4_0 ? RADV_SDMA_TRANSFER_TEMP_PAD_BYTES_SDMA2 : 0;
   return radv_buffer_get_va(cmd_buffer->transfer.copy_temp) + pad;
}

static bool
alloc_transfer_temp_bo(struct radv_cmd_buffer *cmd_buffer)
{
   struct radv_device *device = radv_cmd_buffer_device(cmd_buffer);
   const struct radv_physical_device *const pdev = radv_device_physical(device);
   struct radv_cmd_stream *cs = cmd_buffer->cs;

   if (!cmd_buffer->transfer.copy_temp) {
      /* Allocate twice as much on SDMA2-3 to make space for both the T2T and
       * unaligned buffer/image copy workarounds at the same time.
       *
       * Pad the buffer on SDMA2-3 because SDMA seems to read memory
       * before the linear address for unaligned tiled buffer/image copies.
       */
      const uint32_t pad = pdev->info.sdma_ip_version < SDMA_4_0 ? RADV_SDMA_TRANSFER_TEMP_PAD_BYTES_SDMA2 : 0;
      const uint32_t factor = pdev->info.sdma_ip_version < SDMA_4_0 ? 2 : 1;
      const uint64_t temp_bo_size = RADV_SDMA_TRANSFER_TEMP_BYTES * factor + pad;

      const VkResult r = radv_bo_create(device, &cmd_buffer->vk.base, temp_bo_size, 4096, RADEON_DOMAIN_VRAM,
                                        RADEON_FLAG_NO_CPU_ACCESS | RADEON_FLAG_NO_INTERPROCESS_SHARING,
                                        RADV_BO_PRIORITY_SCRATCH, 0, true, &cmd_buffer->transfer.copy_temp);

      if (r != VK_SUCCESS) {
         vk_command_buffer_set_error(&cmd_buffer->vk, r);
         return false;
      }
   }

   radv_cs_add_buffer(device->ws, cs->b, cmd_buffer->transfer.copy_temp);
   return true;
}

static void gfx_or_compute_copy_memory_to_image(struct radv_cmd_buffer *cmd_buffer,
                                                VkAddressCopyFlagsKHR src_copy_flags, struct radv_image *image,
                                                const VkDeviceMemoryImageCopyKHR *region, bool use_compute);

static void compute_copy_image_to_memory(struct radv_cmd_buffer *cmd_buffer, VkAddressCopyFlagsKHR dst_copy_flags,
                                         struct radv_image *image, const VkDeviceMemoryImageCopyKHR *region);

static void
radv_transfer_fixup_copy_dst_metadata(struct radv_cmd_buffer *cmd_buffer, struct radv_image *image,
                                      VkImageLayout layout, const VkImageSubresourceLayers *subresource,
                                      const VkOffset3D *offset, const VkExtent3D *extent)
{
   /* Only ds images require a fixup. */
   if (vk_format_is_color(image->vk.format))
      return;

   radv_meta_fixup_dst_metadata(cmd_buffer, image, layout, layout, subresource, offset, extent, image->vk.format,
                                false);
}

static void
transfer_copy_memory_image(struct radv_cmd_buffer *cmd_buffer, VkAddressCopyFlagsKHR buffer_flags,
                           struct radv_image *image, const VkDeviceMemoryImageCopyKHR *region, bool to_image)
{
   const struct radv_device *device = radv_cmd_buffer_device(cmd_buffer);
   const struct radv_physical_device *const pdev = radv_device_physical(device);
   struct radv_cmd_stream *cs = cmd_buffer->cs;

   if (!radv_sdma_supports_image(cmd_buffer, image, region->imageLayout, &region->imageSubresource, to_image)) {
      if (!radv_gang_init(cmd_buffer))
         return;

      if (radv_flush_gang_leader_semaphore(cmd_buffer)) {
         radv_wait_gang_leader(cmd_buffer);
         cmd_buffer->gang.flush_bits |= AC_BARRIER_INV_L2;
      }

      radv_gang_cache_flush(cmd_buffer);

      if (to_image) {
         gfx_or_compute_copy_memory_to_image(cmd_buffer, buffer_flags, image, region, true);
      } else {
         compute_copy_image_to_memory(cmd_buffer, buffer_flags, image, region);
      }

      return;
   }

   const VkOffset3D img_offset_el = vk_image_offset_to_elements(&image->vk, region->imageOffset);
   const VkExtent3D img_extent_el = vk_image_extent_to_elements(&image->vk, region->imageExtent);

   struct ac_sdma_surf buf = radv_sdma_get_buf_surf(image, region);
   const struct ac_sdma_surf img =
      radv_sdma_get_surf(cmd_buffer, image, region->imageLayout, region->imageSubresource, img_offset_el);
   const VkExtent3D extent = radv_sdma_get_copy_extent(image, region->imageSubresource, img_extent_el);

   if (ac_sdma_use_unaligned_buffer_image_copy(&pdev->info, &buf, &img, extent.width, extent.height, extent.depth)) {
      if (!alloc_transfer_temp_bo(cmd_buffer))
         return;

      const uint64_t temp_bo_va = get_transfer_temp_va(cmd_buffer);
      radv_sdma_copy_buffer_image_unaligned(device, cs, &buf, &img, extent, temp_bo_va, to_image);
   } else {
      radv_sdma_copy_buffer_image(device, cs, &buf, &img, extent, to_image);
   }

   if (to_image)
      radv_transfer_fixup_copy_dst_metadata(cmd_buffer, image, region->imageLayout, &region->imageSubresource,
                                            &region->imageOffset, &region->imageExtent);
}

void
radv_meta_fixup_dst_metadata(struct radv_cmd_buffer *cmd_buffer, struct radv_image *image, VkImageLayout layout,
                             VkImageLayout stencil_layout, const VkImageSubresourceLayers *subresource,
                             const VkOffset3D *offset, const VkExtent3D *extent, VkFormat view_format, bool before)
{
   const struct radv_device *device = radv_cmd_buffer_device(cmd_buffer);
   const struct radv_physical_device *pdev = radv_device_physical(device);

   const VkImageSubresourceRange range = {
      .aspectMask = subresource->aspectMask,
      .baseMipLevel = subresource->mipLevel,
      .levelCount = 1,
      .baseArrayLayer = subresource->baseArrayLayer,
      .layerCount = vk_image_subresource_layer_count(&image->vk, subresource),
   };
   const bool is_3d = image->vk.image_type == VK_IMAGE_TYPE_3D;
   const VkExtent3D mip_extent = {
      u_minify(image->vk.extent.width, subresource->mipLevel),
      u_minify(image->vk.extent.height, subresource->mipLevel),
      is_3d ? u_minify(image->vk.extent.depth, subresource->mipLevel) : 1,
   };

   const bool is_partial_region = offset->x || offset->y || (is_3d && offset->z) || extent->width != mip_extent.width ||
                                  extent->height != mip_extent.height || (is_3d && extent->depth != mip_extent.depth);
   const uint32_t queue_mask = radv_image_queue_family_mask(image, cmd_buffer->qf);

   if (vk_format_is_color(image->vk.format)) {
      if (!radv_layout_dcc_compressed(device, image, subresource->mipLevel, layout, queue_mask))
         return;

      /* Nothing to do when compressed DCC writes are supported and the view format is compatible. */
      if (radv_image_compress_dcc_on_image_stores(device, image) &&
          radv_dcc_formats_sign_compatible(pdev->info.gfx_level, radv_get_aspect_format(image, subresource->aspectMask),
                                      view_format))
         return;

      if (before) {
         /* For partial regions, DCC is decompressed before because image stores don't write the
          * uncompressed byte to DCC. And then it's needed to re-initialize DCC to its uncompressed
          * state after the copy.
          */
         if (is_partial_region) {
            if (cmd_buffer->qf == RADV_QUEUE_TRANSFER) {
               radv_transfer_decompress_dcc(cmd_buffer, image, &range);
            } else {
               radv_decompress_dcc(cmd_buffer, image, &range);
            }
         }
      } else {
         /* Fixup DCC after a copy on compute, but not for partial copies because decompressing the
          * image also means that DCC is re-initialized to its uncompressed state.
          */
         if (!is_partial_region) {
            if (cmd_buffer->qf == RADV_QUEUE_TRANSFER) {
               radv_sdma_clear_dcc(device, cmd_buffer->cs, image, &range, DCC_UNCOMPRESSED);
               radv_sdma_update_dcc_metadata(device, cmd_buffer->cs, image, &range, false);
            } else {
               cmd_buffer->state.flush_bits |= radv_clear_dcc(cmd_buffer, image, &range, DCC_UNCOMPRESSED);
               radv_update_dcc_metadata(cmd_buffer, image, &range, false);
            }
         }
      }
      return;
   }

   if (pdev->info.gfx_level >= GFX12) {
      /* Expand HiZ to [0,1] because image stores to the Z image have no access to HiZ data. This
       * executes in parallel with the caller's dispatch.
       */
      if (radv_image_has_hiz(image) && (subresource->aspectMask & VK_IMAGE_ASPECT_DEPTH_BIT) && !before) {
         if (cmd_buffer->qf == RADV_QUEUE_TRANSFER) {
            radv_sdma_clear_hiz(device, cmd_buffer->cs, image, &range, radv_gfx12_get_hiz_initial_value());
         } else {
            radv_expand_hiz_range(cmd_buffer, image, &range);
         }
      }
   } else {
      if (!radv_htile_enabled(image, subresource->mipLevel))
         return;

      const bool has_hiz = subresource->aspectMask & VK_IMAGE_ASPECT_DEPTH_BIT;
      const bool has_z_compression =
         subresource->aspectMask & VK_IMAGE_ASPECT_DEPTH_BIT &&
         radv_layout_is_htile_compressed(device, image, subresource->mipLevel, layout, queue_mask);
      const bool has_stencil_compression =
         subresource->aspectMask & VK_IMAGE_ASPECT_STENCIL_BIT &&
         radv_layout_is_htile_compressed(device, image, subresource->mipLevel, stencil_layout, queue_mask);
      const bool image_stores_decompress = radv_image_decompress_htile_on_image_stores(device, image);

      /* To keep it simple, we just decompress if the region is not the whole subresource.
       * If the region is the whole subresource, decompression is useless because there are
       * no pixels to preserve, so we just clear HTILE to uncompressed after the caller's
       * dispatch.
       */
      const bool decompress_before =
         is_partial_region && (has_z_compression || has_stencil_compression) && !image_stores_decompress;

      if (before) {
         if (decompress_before) {
            radv_describe_barrier_start(cmd_buffer, RGP_BARRIER_UNKNOWN_REASON);
            if (cmd_buffer->qf == RADV_QUEUE_TRANSFER) {
               radv_transfer_decompress_depth_stencil(cmd_buffer, image, &range);
            } else {
               radv_decompress_depth_stencil(cmd_buffer, image, &range, NULL);
            }
            radv_describe_barrier_end(cmd_buffer);
         }
      } else if (!decompress_before && (has_hiz || has_stencil_compression)) {
         /* Decompression does this for us, so we have to do this only if we don't decompress.
          *
          * Reset HTILE after the caller's dispatch or in parallel with it. Certain HTILE fields
          * are preserved if necessary.
          *
          * This expands Z bounds in HTILE and sets the HTILE compression bits to uncompressed if
          * image stores don't decompress.
          *
          * If Z compression is disabled (like with the GENERAL layout), HiZ stays enabled, so we
          * must expand the Z bounds in this case too.
          */
         enum radv_meta_htile_preserve_flags preserve = RADV_HTILE_DYNAMIC_ZRANGE_PRECISION;

         /* Each HTILE element represents one 8x8 tile. */
         const VkOffset2D htile_offset = {ROUND_DOWN_TO(offset->x, 8), ROUND_DOWN_TO(offset->y, 8)};
         const VkExtent2D htile_extent = {align(offset->x + extent->width, 8), align(offset->y + extent->height, 8)};
         const bool is_partial_htile_region = htile_offset.x || htile_offset.y ||
                                              htile_extent.width < mip_extent.width ||
                                              htile_extent.height < mip_extent.height;

         /* The tiles outside the region may still be compressed, so we must preserve that. */
         if (image_stores_decompress && is_partial_htile_region) {
            preserve |=
               (has_z_compression ? RADV_HTILE_PRESERVE_Z_COMPRESSION | RADV_HTILE_PRESERVE_HIZ_OF_CLEARED_TILES : 0) |
               (has_stencil_compression ? RADV_HTILE_PRESERVE_STENCIL_COMPRESSION : 0);
         }

         /* If image stores update HTILE, we must wait before clearing, otherwise image stores
          * from the caller's dispatch updating HTILE would race with this HTILE clear.
          *
          * Note that this expects that the caller uses a compute shader.
          */
         if (image_stores_decompress) {
            cmd_buffer->state.flush_bits |=
               AC_BARRIER_SYNC_CS |
               radv_src_access_flush(cmd_buffer, VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT,
                                     VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT, 0, image, &range) |
               radv_dst_access_flush(cmd_buffer, VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT,
                                     VK_ACCESS_2_SHADER_STORAGE_READ_BIT, 0, image, &range);
         }

         if (cmd_buffer->qf == RADV_QUEUE_TRANSFER) {
            radv_transfer_clear_htile(cmd_buffer, image, &range, radv_get_htile_initial_value(device, image), preserve);
         } else {
            cmd_buffer->state.flush_bits |= radv_clear_htile_rmw_to_uncompressed(cmd_buffer, image, &range, preserve);
         }
      }
   }
}

void
radv_xclipse_rgb96_refresh(struct radv_cmd_buffer *cmd_buffer, struct radv_image *image)
{
   struct radv_image *shadow = image->xclipse_rgb96_sample;
   if (!shadow || !image->bindings[0].bo || cmd_buffer->qf == RADV_QUEUE_TRANSFER)
      return;

   struct radv_device *device = radv_cmd_buffer_device(cmd_buffer);
   const struct radv_physical_device *pdev = radv_device_physical(device);
   const struct radeon_surf *surface = &image->planes[0].surface;
   const uint64_t offset = ac_surface_get_plane_offset(pdev->info.gfx_level, surface, 0, 0) +
                           surface->u.gfx9.offset[0];
   if (offset >= image->bindings[0].range) {
      vk_command_buffer_set_error(&cmd_buffer->vk, VK_ERROR_UNKNOWN);
      return;
   }

   const VkImageSubresourceLayers subresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1};
   struct radv_meta_blit2d_surf dst = radv_blit_surf_for_image_level_layer(shadow, VK_IMAGE_LAYOUT_GENERAL,
                                                                            &subresource);
   struct radv_meta_blit2d_buffer src = {
      .addr = image->bindings[0].addr + offset,
      .size = image->bindings[0].range - offset,
      .pitch = surface->u.gfx9.surf_pitch * surface->bpe / 12,
      .rgb_component_stride = true,
      .format = VK_FORMAT_R32_UINT,
      .copy_flags = radv_get_copy_flags_from_bo(image->bindings[0].bo),
   };
   const VkOffset3D origin = {0, 0, 0};
   const VkExtent3D extent = image->vk.extent;
   radv_cs_add_buffer(device->ws, cmd_buffer->cs->b, image->bindings[0].bo);
   radv_cs_add_buffer(device->ws, cmd_buffer->cs->b, shadow->bindings[0].bo);
   cmd_buffer->state.flush_bits |= AC_BARRIER_SYNC_CS | AC_BARRIER_SYNC_PS | AC_BARRIER_WB_L2 |
                                   AC_BARRIER_INV_L2 | AC_BARRIER_INV_VMEM;
   radv_meta_buffer_to_image_cs(cmd_buffer, &src, &dst, &origin, &extent);
   cmd_buffer->state.flush_bits |= AC_BARRIER_SYNC_CS | AC_BARRIER_INV_VMEM;
}

static void
gfx_or_compute_copy_memory_to_image(struct radv_cmd_buffer *cmd_buffer, VkAddressCopyFlagsKHR src_copy_flags,
                                    struct radv_image *image, const VkDeviceMemoryImageCopyKHR *region,
                                    bool use_compute)
{
   struct radv_device *device = radv_cmd_buffer_device(cmd_buffer);
   const struct radv_physical_device *pdev = radv_device_physical(device);

   /* The Vulkan 1.0 spec says "dstImage must have a sample count equal to
    * VK_SAMPLE_COUNT_1_BIT."
    */
   assert(image->vk.samples == 1);

   /**
    * From the Vulkan 1.0.6 spec: 18.3 Copying Data Between Images
    *    extent is the size in texels of the source image to copy in width,
    *    height and depth. 1D images use only x and width. 2D images use x, y,
    *    width and height. 3D images use x, y, z, width, height and depth.
    *
    *
    * Also, convert the offsets and extent from units of texels to units of
    * blocks - which is the highest resolution accessible in this command.
    */
   const VkOffset3D img_offset_el = vk_image_offset_to_elements(&image->vk, region->imageOffset);

   /* Start creating blit rect */
   const VkExtent3D img_extent_el = vk_image_extent_to_elements(&image->vk, region->imageExtent);

   /* Create blit surfaces */
   struct radv_meta_blit2d_surf img_bsurf =
      radv_blit_surf_for_image_level_layer(image, region->imageLayout, &region->imageSubresource);

   if (!radv_is_buffer_format_supported(img_bsurf.format, NULL)) {
      const uint32_t queue_mask = radv_image_queue_family_mask(image, cmd_buffer->qf);
      const VkFormat raw_format = vk_format_for_size(vk_format_get_blocksize(img_bsurf.format));

      if (!radv_dcc_formats_compatible(pdev->info.gfx_level, img_bsurf.format, raw_format, NULL) &&
          radv_layout_dcc_compressed(device, image, region->imageSubresource.mipLevel, region->imageLayout,
                                     queue_mask)) {
         radv_describe_barrier_start(cmd_buffer, RGP_BARRIER_UNKNOWN_REASON);

         /* DCC decompression is done by radv_meta_fixup_dst_metadata for compute when image stores with DCC
          * are unsupported and when the DCC formats are incompatible.
          */
         if (!use_compute) {
            radv_decompress_dcc(
               cmd_buffer, image,
               &(VkImageSubresourceRange){
                  .aspectMask = region->imageSubresource.aspectMask,
                  .baseMipLevel = region->imageSubresource.mipLevel,
                  .levelCount = 1,
                  .baseArrayLayer = region->imageSubresource.baseArrayLayer,
                  .layerCount = vk_image_subresource_layer_count(&image->vk, &region->imageSubresource),
               });
         }
         img_bsurf.disable_compression = true;

         radv_describe_barrier_end(cmd_buffer);
      }

      img_bsurf.format = raw_format;
   }

   if (use_compute) {
      radv_meta_fixup_dst_metadata(cmd_buffer, image, region->imageLayout, region->imageLayout,
                                   &region->imageSubresource, &region->imageOffset, &region->imageExtent,
                                   img_bsurf.format, true);
   }

   const struct vk_image_buffer_layout buf_layout = vk_image_memory_copy_layout(&image->vk, region);
   struct radv_meta_blit2d_buffer buf_bsurf = {
      .addr = region->addressRange.address,
      .size = region->addressRange.size,
      .format = img_bsurf.format,
      .pitch = buf_layout.row_stride_B / buf_layout.element_size_B,
      .copy_flags = src_copy_flags,
   };
   if (radv_xclipse_rgb_image(pdev, &image->vk))
      buf_bsurf.format = radv_xclipse_rgb_component_format(image->vk.format);

   if (image->vk.image_type == VK_IMAGE_TYPE_3D)
      img_bsurf.layer = img_offset_el.z;
   /* Loop through each 3D or array slice */
   unsigned num_slices_3d = img_extent_el.depth;
   unsigned num_slices_array = vk_image_subresource_layer_count(&image->vk, &region->imageSubresource);
   unsigned slice_3d = 0;
   unsigned slice_array = 0;
   while (slice_3d < num_slices_3d && slice_array < num_slices_array) {
      /* Perform Blit */
      if (use_compute) {
         radv_meta_buffer_to_image_cs(cmd_buffer, &buf_bsurf, &img_bsurf, &img_offset_el, &img_extent_el);
      } else {
         radv_gfx_copy_memory_to_image(cmd_buffer, &buf_bsurf, &img_bsurf, &img_offset_el, &img_extent_el);
      }

      /* Once we've done the blit, all of the actual information about
       * the image is embedded in the command buffer so we can just
       * increment the offset directly in the image effectively
       * re-binding it to different backing memory.
       */
      buf_bsurf.offset += buf_layout.image_stride_B;
      img_bsurf.layer++;
      if (image->vk.image_type == VK_IMAGE_TYPE_3D)
         slice_3d++;
      else
         slice_array++;
   }

   if (use_compute) {
      radv_meta_fixup_dst_metadata(cmd_buffer, image, region->imageLayout, region->imageLayout,
                                   &region->imageSubresource, &region->imageOffset, &region->imageExtent,
                                   img_bsurf.format, false);
   }
}

static void
radv_CmdCopyBufferToImage2_impl(VkCommandBuffer commandBuffer, const VkCopyBufferToImageInfo2 *pCopyBufferToImageInfo)
{
   VK_FROM_HANDLE(radv_cmd_buffer, cmd_buffer, commandBuffer);
   VK_FROM_HANDLE(radv_buffer, src_buffer, pCopyBufferToImageInfo->srcBuffer);
   VK_FROM_HANDLE(radv_image, dst_image, pCopyBufferToImageInfo->dstImage);
   struct radv_device *device = radv_cmd_buffer_device(cmd_buffer);
   const struct radv_physical_device *pdev = radv_device_physical(device);
   struct radv_cmd_stream *cs = cmd_buffer->cs;

   const VkAddressCopyFlagsKHR src_copy_flags = radv_get_copy_flags_from_bo(src_buffer->bo);

   radv_suspend_conditional_rendering(cmd_buffer);

   radv_meta_begin(cmd_buffer);

   radv_cs_add_buffer(device->ws, cs->b, src_buffer->bo);

   for (unsigned r = 0; r < pCopyBufferToImageInfo->regionCount; r++) {
      const VkBufferImageCopy2 *region = &pCopyBufferToImageInfo->pRegions[r];
      const VkImageAspectFlags aspect_mask = region->imageSubresource.aspectMask;
      const unsigned bind_idx = dst_image->disjoint ? radv_plane_from_aspect(aspect_mask) : 0;

      radv_cs_add_buffer(device->ws, cs->b, dst_image->bindings[bind_idx].bo);

      const VkDeviceMemoryImageCopyKHR copy = {
         .sType = VK_STRUCTURE_TYPE_DEVICE_MEMORY_IMAGE_COPY_KHR,
         .addressRange = vk_device_address_range(&src_buffer->vk, region->bufferOffset, VK_WHOLE_SIZE),
         .addressRowLength = region->bufferRowLength,
         .addressImageHeight = region->bufferImageHeight,
         .imageSubresource = region->imageSubresource,
         .imageLayout = pCopyBufferToImageInfo->dstImageLayout,
         .imageOffset = region->imageOffset,
         .imageExtent = region->imageExtent,
      };

      if (radv_xclipse_pvrtc1_format(pdev, dst_image->vk.format)) {
         radv_meta_copy_pvrtc1_memory(cmd_buffer, dst_image, &copy, src_copy_flags, true);
         continue;
      }
      if (quasar_meta_upload_bc_region(cmd_buffer, dst_image, &copy, src_copy_flags,
                                      gfx_or_compute_copy_memory_to_image))
         continue;

      if (cmd_buffer->qf == RADV_QUEUE_TRANSFER) {
         transfer_copy_memory_image(cmd_buffer, src_copy_flags, dst_image, &copy, true);
      } else {
         const bool use_compute =
            cmd_buffer->qf == RADV_QUEUE_COMPUTE || !radv_image_is_renderable(dst_image) ||
            radv_xclipse_rgb_image(pdev, &dst_image->vk) ||
            ((pdev->drirc.performance.image_meta_path == RADV_IMAGE_META_PATH_COMPUTE ||
              pdev->drirc.performance.image_meta_path == RADV_IMAGE_META_PATH_FAST_CLEAR_ELSE_COMPUTE) &&
             !vk_format_is_depth_or_stencil(dst_image->vk.format));
         gfx_or_compute_copy_memory_to_image(cmd_buffer, src_copy_flags, dst_image, &copy, use_compute);
      }
   }

   if (radv_is_format_emulated(pdev, dst_image->vk.format) && cmd_buffer->qf != RADV_QUEUE_TRANSFER &&
       quasar_bc_decoded_format(dst_image->vk.format) == VK_FORMAT_UNDEFINED) {
      cmd_buffer->state.flush_bits |= AC_BARRIER_SYNC_CS | AC_BARRIER_SYNC_PS |
                                      radv_src_access_flush(cmd_buffer, VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT,
                                                            VK_ACCESS_2_TRANSFER_WRITE_BIT, 0, dst_image, NULL) |
                                      radv_dst_access_flush(cmd_buffer, VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT,
                                                            VK_ACCESS_2_TRANSFER_READ_BIT, 0, dst_image, NULL);

      const enum util_format_layout format_layout = radv_format_description(dst_image->vk.format)->layout;
      for (unsigned r = 0; r < pCopyBufferToImageInfo->regionCount; r++) {
         if (format_layout == UTIL_FORMAT_LAYOUT_ASTC) {
            radv_meta_decode_astc(cmd_buffer, dst_image, pCopyBufferToImageInfo->dstImageLayout,
                                  &pCopyBufferToImageInfo->pRegions[r].imageSubresource,
                                  pCopyBufferToImageInfo->pRegions[r].imageOffset,
                                  pCopyBufferToImageInfo->pRegions[r].imageExtent);
         } else {
            radv_meta_decode_etc(cmd_buffer, dst_image, pCopyBufferToImageInfo->dstImageLayout,
                                 &pCopyBufferToImageInfo->pRegions[r].imageSubresource,
                                 pCopyBufferToImageInfo->pRegions[r].imageOffset,
                                 pCopyBufferToImageInfo->pRegions[r].imageExtent);
         }
      }
   }

   radv_xclipse_rgb96_refresh(cmd_buffer, dst_image);
   radv_meta_end(cmd_buffer);

   radv_resume_conditional_rendering(cmd_buffer);
}

VKAPI_ATTR void VKAPI_CALL
radv_CmdCopyMemoryToImageKHR(VkCommandBuffer commandBuffer, const VkCopyDeviceMemoryImageInfoKHR *pCopyMemoryInfo)
{
   VK_FROM_HANDLE(radv_cmd_buffer, cmd_buffer, commandBuffer);
   VK_FROM_HANDLE(radv_image, dst_image, pCopyMemoryInfo->image);
   struct radv_device *device = radv_cmd_buffer_device(cmd_buffer);
   const struct radv_physical_device *pdev = radv_device_physical(device);
   struct radv_cmd_stream *cs = cmd_buffer->cs;

   radv_suspend_conditional_rendering(cmd_buffer);

   radv_meta_begin(cmd_buffer);

   for (unsigned r = 0; r < pCopyMemoryInfo->regionCount; r++) {
      const VkDeviceMemoryImageCopyKHR *region = &pCopyMemoryInfo->pRegions[r];
      const VkImageAspectFlags aspect_mask = region->imageSubresource.aspectMask;
      const unsigned bind_idx = dst_image->disjoint ? radv_plane_from_aspect(aspect_mask) : 0;

      radv_cs_add_buffer(device->ws, cs->b, dst_image->bindings[bind_idx].bo);

      VkAddressCopyFlagsKHR copy_flags = radv_get_copy_flags_from_command_flags(region->addressFlags);

      if (radv_xclipse_pvrtc1_format(pdev, dst_image->vk.format)) {
         radv_meta_copy_pvrtc1_memory(cmd_buffer, dst_image, region, copy_flags, true);
      } else if (dst_image->xclipse_bc7_astc_only &&
                 quasar_meta_upload_bc_region(cmd_buffer, dst_image, region, copy_flags,
                                             gfx_or_compute_copy_memory_to_image)) {
         continue;
      } else if (cmd_buffer->qf == RADV_QUEUE_TRANSFER) {
         transfer_copy_memory_image(cmd_buffer, copy_flags, dst_image, region, true);
      } else {
         const bool use_compute =
            cmd_buffer->qf == RADV_QUEUE_COMPUTE || !radv_image_is_renderable(dst_image) ||
            radv_xclipse_rgb_image(pdev, &dst_image->vk) ||
            pdev->drirc.performance.image_meta_path == RADV_IMAGE_META_PATH_COMPUTE ||
            pdev->drirc.performance.image_meta_path == RADV_IMAGE_META_PATH_FAST_CLEAR_ELSE_COMPUTE;
         gfx_or_compute_copy_memory_to_image(cmd_buffer, copy_flags, dst_image, region, use_compute);
      }
   }

   if (!dst_image->xclipse_bc7_astc_only &&
       radv_is_format_emulated(pdev, dst_image->vk.format) && cmd_buffer->qf != RADV_QUEUE_TRANSFER) {
      cmd_buffer->state.flush_bits |= AC_BARRIER_SYNC_CS | AC_BARRIER_SYNC_PS |
                                      radv_src_access_flush(cmd_buffer, VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT,
                                                            VK_ACCESS_TRANSFER_WRITE_BIT, 0, dst_image, NULL) |
                                      radv_dst_access_flush(cmd_buffer, VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT,
                                                            VK_ACCESS_TRANSFER_READ_BIT, 0, dst_image, NULL);

      const enum util_format_layout format_layout = radv_format_description(dst_image->vk.format)->layout;
      for (unsigned r = 0; r < pCopyMemoryInfo->regionCount; r++) {
         const VkDeviceMemoryImageCopyKHR *region = &pCopyMemoryInfo->pRegions[r];

         if (format_layout == UTIL_FORMAT_LAYOUT_ASTC) {
            radv_meta_decode_astc(cmd_buffer, dst_image, region->imageLayout, &region->imageSubresource,
                                  region->imageOffset, region->imageExtent);
         } else {
            if (radv_bc_emulation_format(dst_image->vk.format) != VK_FORMAT_UNDEFINED) {
               quasar_meta_decode_bc(cmd_buffer, dst_image, region->imageLayout, &region->imageSubresource,
                                   region->imageOffset, region->imageExtent);
            } else {
               radv_meta_decode_etc(cmd_buffer, dst_image, region->imageLayout, &region->imageSubresource,
                                    region->imageOffset, region->imageExtent);
            }
         }
      }

      /* Once for the whole run of decodes, not once per region. */
      if (format_layout != UTIL_FORMAT_LAYOUT_ASTC && radv_bc_emulation_format(dst_image->vk.format) != VK_FORMAT_UNDEFINED)
         quasar_meta_finish_bc_upload(cmd_buffer, dst_image, pCopyMemoryInfo->regionCount);
   }

   radv_xclipse_rgb96_refresh(cmd_buffer, dst_image);
   radv_meta_end(cmd_buffer);

   radv_resume_conditional_rendering(cmd_buffer);
}

static void
compute_copy_image_to_memory(struct radv_cmd_buffer *cmd_buffer, VkAddressCopyFlagsKHR dst_copy_flags,
                             struct radv_image *image, const VkDeviceMemoryImageCopyKHR *region)
{
   struct radv_device *device = radv_cmd_buffer_device(cmd_buffer);
   const struct radv_physical_device *pdev = radv_device_physical(device);
   if (image->xclipse_bc7_astc_only) {
      quasar_meta_readback_bc7(cmd_buffer, image, region);
      return;
   }

   /**
    * From the Vulkan 1.0.6 spec: 18.3 Copying Data Between Images
    *    extent is the size in texels of the source image to copy in width,
    *    height and depth. 1D images use only x and width. 2D images use x, y,
    *    width and height. 3D images use x, y, z, width, height and depth.
    *
    *
    * Also, convert the offsets and extent from units of texels to units of
    * blocks - which is the highest resolution accessible in this command.
    */
   const VkOffset3D img_offset_el = vk_image_offset_to_elements(&image->vk, region->imageOffset);
   const VkExtent3D bufferExtent = {
      .width = region->addressRowLength ? region->addressRowLength : region->imageExtent.width,
      .height = region->addressImageHeight ? region->addressImageHeight : region->imageExtent.height,
   };
   const VkExtent3D buf_extent_el = vk_image_extent_to_elements(&image->vk, bufferExtent);

   /* Start creating blit rect */
   const VkExtent3D img_extent_el = vk_image_extent_to_elements(&image->vk, region->imageExtent);

   /* Create blit surfaces */
   struct radv_meta_blit2d_surf img_info =
      radv_blit_surf_for_image_level_layer(image, region->imageLayout, &region->imageSubresource);

   if (!radv_is_buffer_format_supported(img_info.format, NULL)) {
      const uint32_t queue_mask = radv_image_queue_family_mask(image, cmd_buffer->qf);
      const VkFormat raw_format = vk_format_for_size(vk_format_get_blocksize(img_info.format));

      if (!radv_dcc_formats_compatible(pdev->info.gfx_level, img_info.format, raw_format, NULL) &&
          radv_layout_dcc_compressed(device, image, region->imageSubresource.mipLevel, region->imageLayout,
                                     queue_mask)) {
         radv_describe_barrier_start(cmd_buffer, RGP_BARRIER_UNKNOWN_REASON);

         const VkImageSubresourceRange range = {
            .aspectMask = region->imageSubresource.aspectMask,
            .baseMipLevel = region->imageSubresource.mipLevel,
            .levelCount = 1,
            .baseArrayLayer = region->imageSubresource.baseArrayLayer,
            .layerCount = vk_image_subresource_layer_count(&image->vk, &region->imageSubresource),
         };

         if (cmd_buffer->qf == RADV_QUEUE_TRANSFER) {
            radv_transfer_decompress_dcc(cmd_buffer, image, &range);
         } else {
            radv_decompress_dcc(cmd_buffer, image, &range);
         }

         img_info.disable_compression = true;

         radv_describe_barrier_end(cmd_buffer);
      }

      img_info.format = raw_format;
   }

   struct radv_meta_blit2d_buffer buf_info = {
      .addr = region->addressRange.address,
      .size = region->addressRange.size,
      .format = img_info.format,
      .pitch = buf_extent_el.width,
      .copy_flags = dst_copy_flags,
   };
   const bool rgb8 = radv_xclipse_rgb_image(pdev, &image->vk);
   if (rgb8)
      buf_info.format = radv_xclipse_rgb_component_format(image->vk.format);

   if (image->vk.image_type == VK_IMAGE_TYPE_3D)
      img_info.layer = img_offset_el.z;
   /* Loop through each 3D or array slice */
   unsigned num_slices_3d = img_extent_el.depth;
   unsigned num_slices_array = vk_image_subresource_layer_count(&image->vk, &region->imageSubresource);
   unsigned slice_3d = 0;
   unsigned slice_array = 0;
   while (slice_3d < num_slices_3d && slice_array < num_slices_array) {
      /* Perform Blit */
      radv_meta_image_to_buffer(cmd_buffer, &img_info, &buf_info, &img_offset_el, &img_extent_el);

      buf_info.offset += (uint64_t)buf_extent_el.width * buf_extent_el.height * (rgb8 ? 3 * radv_xclipse_rgb_component_bytes(image->vk.format) : img_info.bs);
      img_info.layer++;
      if (image->vk.image_type == VK_IMAGE_TYPE_3D)
         slice_3d++;
      else
         slice_array++;
   }
}

static void
radv_CmdCopyImageToBuffer2_impl(VkCommandBuffer commandBuffer, const VkCopyImageToBufferInfo2 *pCopyImageToBufferInfo)
{
   VK_FROM_HANDLE(radv_cmd_buffer, cmd_buffer, commandBuffer);
   VK_FROM_HANDLE(radv_image, src_image, pCopyImageToBufferInfo->srcImage);
   VK_FROM_HANDLE(radv_buffer, dst_buffer, pCopyImageToBufferInfo->dstBuffer);
   struct radv_device *device = radv_cmd_buffer_device(cmd_buffer);
   struct radv_cmd_stream *cs = cmd_buffer->cs;

   const VkAddressCopyFlagsKHR dst_copy_flags = radv_get_copy_flags_from_bo(dst_buffer->bo);

   radv_suspend_conditional_rendering(cmd_buffer);

   radv_meta_begin(cmd_buffer);

   radv_cs_add_buffer(device->ws, cs->b, dst_buffer->bo);

   for (unsigned r = 0; r < pCopyImageToBufferInfo->regionCount; r++) {
      const VkBufferImageCopy2 *region = &pCopyImageToBufferInfo->pRegions[r];
      const VkImageAspectFlags aspect_mask = region->imageSubresource.aspectMask;
      const unsigned bind_idx = src_image->disjoint ? radv_plane_from_aspect(aspect_mask) : 0;

      radv_cs_add_buffer(device->ws, cs->b, src_image->bindings[bind_idx].bo);

      VkDeviceMemoryImageCopyKHR copy = {
         .sType = VK_STRUCTURE_TYPE_DEVICE_MEMORY_IMAGE_COPY_KHR,
         .addressRange = vk_device_address_range(&dst_buffer->vk, region->bufferOffset, VK_WHOLE_SIZE),
         .addressFlags = dst_buffer->vk.address_flags,
         .addressRowLength = region->bufferRowLength,
         .addressImageHeight = region->bufferImageHeight,
         .imageSubresource = region->imageSubresource,
         .imageLayout = pCopyImageToBufferInfo->srcImageLayout,
         .imageOffset = region->imageOffset,
         .imageExtent = region->imageExtent,
      };

      if (radv_xclipse_pvrtc1_format(radv_device_physical(device), src_image->vk.format)) {
         radv_meta_copy_pvrtc1_memory(cmd_buffer, src_image, &copy, dst_copy_flags, false);
      } else if (cmd_buffer->qf == RADV_QUEUE_TRANSFER) {
         transfer_copy_memory_image(cmd_buffer, dst_copy_flags, src_image, &copy, false);
      } else {
         compute_copy_image_to_memory(cmd_buffer, dst_copy_flags, src_image, &copy);
      }
   }

   radv_meta_end(cmd_buffer);

   radv_resume_conditional_rendering(cmd_buffer);
}

VKAPI_ATTR void VKAPI_CALL
radv_CmdCopyImageToMemoryKHR(VkCommandBuffer commandBuffer, const VkCopyDeviceMemoryImageInfoKHR *pCopyMemoryInfo)
{
   VK_FROM_HANDLE(radv_cmd_buffer, cmd_buffer, commandBuffer);
   VK_FROM_HANDLE(radv_image, src_image, pCopyMemoryInfo->image);
   struct radv_device *device = radv_cmd_buffer_device(cmd_buffer);
   struct radv_cmd_stream *cs = cmd_buffer->cs;

   radv_suspend_conditional_rendering(cmd_buffer);

   radv_meta_begin(cmd_buffer);

   for (unsigned r = 0; r < pCopyMemoryInfo->regionCount; r++) {
      const VkDeviceMemoryImageCopyKHR *region = &pCopyMemoryInfo->pRegions[r];
      const VkImageAspectFlags aspect_mask = region->imageSubresource.aspectMask;
      const unsigned bind_idx = src_image->disjoint ? radv_plane_from_aspect(aspect_mask) : 0;

      VkAddressCopyFlagsKHR copy_flags = radv_get_copy_flags_from_command_flags(region->addressFlags);

      radv_cs_add_buffer(device->ws, cs->b, src_image->bindings[bind_idx].bo);

      if (radv_xclipse_pvrtc1_format(radv_device_physical(device), src_image->vk.format)) {
         radv_meta_copy_pvrtc1_memory(cmd_buffer, src_image, region, copy_flags, false);
      } else if (cmd_buffer->qf == RADV_QUEUE_TRANSFER) {
         transfer_copy_memory_image(cmd_buffer, copy_flags, src_image, region, false);
      } else {
         compute_copy_image_to_memory(cmd_buffer, copy_flags, src_image, region);
      }
   }

   radv_meta_end(cmd_buffer);

   radv_resume_conditional_rendering(cmd_buffer);
}

static void
transfer_copy_image(struct radv_cmd_buffer *cmd_buffer, struct radv_image *src_image, VkImageLayout src_image_layout,
                    struct radv_image *dst_image, VkImageLayout dst_image_layout, const VkImageCopy2 *region)
{
   struct radv_device *device = radv_cmd_buffer_device(cmd_buffer);
   const struct radv_physical_device *const pdev = radv_device_physical(device);
   struct radv_cmd_stream *cs = cmd_buffer->cs;
   unsigned int dst_aspect_mask_remaining = region->dstSubresource.aspectMask;
   VkImageSubresourceLayers src_subresource = region->srcSubresource;
   VkImageSubresourceLayers dst_subresource = region->dstSubresource;
   const VkImageAspectFlags src_aspect_mask = region->srcSubresource.aspectMask;
   const unsigned src_bind_idx = src_image->disjoint ? radv_plane_from_aspect(src_aspect_mask) : 0;
   const VkImageAspectFlags dst_aspect_mask = region->dstSubresource.aspectMask;
   const unsigned dst_bind_idx = dst_image->disjoint ? radv_plane_from_aspect(dst_aspect_mask) : 0;

   radv_cs_add_buffer(device->ws, cs->b, src_image->bindings[src_bind_idx].bo);
   radv_cs_add_buffer(device->ws, cs->b, dst_image->bindings[dst_bind_idx].bo);

   assert(radv_sdma_supports_image(cmd_buffer, src_image, src_image_layout, &src_subresource, false) &&
          radv_sdma_supports_image(cmd_buffer, dst_image, dst_image_layout, &dst_subresource, true));

   const VkOffset3D dst_offset_el = vk_image_offset_to_elements(&dst_image->vk, region->dstOffset);
   const VkOffset3D src_offset_el = vk_image_offset_to_elements(&src_image->vk, region->srcOffset);
   const VkExtent3D img_extent_el = vk_image_extent_to_elements(&src_image->vk, region->extent);

   u_foreach_bit (b, region->srcSubresource.aspectMask) {
      src_subresource.aspectMask = BITFIELD_BIT(b);
      dst_subresource.aspectMask = BITFIELD_BIT(u_bit_scan(&dst_aspect_mask_remaining));

      const struct ac_sdma_surf src =
         radv_sdma_get_surf(cmd_buffer, src_image, src_image_layout, src_subresource, src_offset_el);
      const struct ac_sdma_surf dst =
         radv_sdma_get_surf(cmd_buffer, dst_image, dst_image_layout, dst_subresource, dst_offset_el);
      const VkExtent3D extent = radv_sdma_get_copy_extent(src_image, src_subresource, img_extent_el);

      if (ac_sdma_use_t2t_scanline_copy(&pdev->info, &src, &dst, extent.width, extent.height, extent.depth)) {
         if (!alloc_transfer_temp_bo(cmd_buffer))
            return;

         const uint64_t temp_bo_va = get_transfer_temp_va(cmd_buffer);
         radv_sdma_copy_image_t2t_scanline(device, cs, &src, &dst, extent, temp_bo_va);
      } else {
         radv_sdma_copy_image(device, cs, &src, &dst, extent);
      }
   }

   radv_transfer_fixup_copy_dst_metadata(cmd_buffer, dst_image, dst_image_layout, &region->dstSubresource,
                                         &region->dstOffset, &region->extent);
}

static VkFormat
radv_get_compat_color_ds_format(VkFormat format)
{
   switch (format) {
   case VK_FORMAT_R8_UNORM:
   case VK_FORMAT_R8_SNORM:
   case VK_FORMAT_R8_UINT:
   case VK_FORMAT_R8_SINT:
      return VK_FORMAT_R8_UINT;
      break;
   case VK_FORMAT_R16_SFLOAT:
   case VK_FORMAT_R16_UNORM:
   case VK_FORMAT_R16_SNORM:
   case VK_FORMAT_R16_UINT:
   case VK_FORMAT_R16_SINT:
      return VK_FORMAT_R16_UNORM;
   case VK_FORMAT_R32_SFLOAT:
   case VK_FORMAT_R32_SINT:
   case VK_FORMAT_R32_UINT:
      return VK_FORMAT_R32_SFLOAT;
   default:
      UNREACHABLE("invalid color format for color to depth/stencil image copy.");
   }
}

struct radv_copy_info {
   VkOffset3D src_offset;
   VkOffset3D dst_offset;
   VkExtent3D src_extent;
   VkExtent3D dst_extent;
   VkFormat src_format;
   VkFormat dst_format;
   bool src_needs_dcc_decompress;
   bool dst_needs_dcc_decompress;
};

static void
get_copy_info(struct radv_cmd_buffer *cmd_buffer, struct radv_image *src_image, struct radv_image *dst_image,
              VkImageLayout src_image_layout, VkImageLayout dst_image_layout, const VkImageCopy2 *region,
              struct radv_copy_info *out)
{
   struct radv_device *device = radv_cmd_buffer_device(cmd_buffer);
   const struct radv_physical_device *pdev = radv_device_physical(device);

   /* From the Vulkan 1.0 spec:
    *
    *    vkCmdCopyImage can be used to copy image data between multisample images, but both images must have the same
    *    number of samples.
    */
   assert(src_image->vk.samples == dst_image->vk.samples);
   /* From the Vulkan 1.3 spec:
    *
    *    Multi-planar images can only be copied on a per-plane basis, and the subresources used in each region when
    *    copying to or from such images must specify only one plane, though different regions can specify different
    *    planes.
    */
   assert(src_image->plane_count == 1 || util_is_power_of_two_nonzero(region->srcSubresource.aspectMask));
   assert(dst_image->plane_count == 1 || util_is_power_of_two_nonzero(region->dstSubresource.aspectMask));

   /**
    * From the Vulkan 1.0.6 spec: 18.4 Copying Data Between Buffers and Images
    *    imageExtent is the size in texels of the image to copy in width, height
    *    and depth. 1D images use only x and width. 2D images use x, y, width
    *    and height. 3D images use x, y, z, width, height and depth.
    *
    * Also, convert the offsets and extent from units of texels to units of
    * blocks - which is the highest resolution accessible in this command.
    */
   out->dst_offset = vk_image_offset_to_elements(&dst_image->vk, region->dstOffset);
   out->src_offset = vk_image_offset_to_elements(&src_image->vk, region->srcOffset);

   /*
    * From Vulkan 1.0.68, "Copying Data Between Images":
    *    "When copying between compressed and uncompressed formats
    *     the extent members represent the texel dimensions of the
    *     source image and not the destination."
    * However, we must use the destination image type to avoid
    * clamping depth when copying multiple layers of a 2D image to
    * a 3D image.
    */
   out->src_extent = vk_image_extent_to_elements(&src_image->vk, region->extent);

   out->dst_extent = (VkExtent3D){
      out->src_extent.width,
      out->src_extent.height,
      dst_image->vk.image_type == VK_IMAGE_TYPE_3D ? region->extent.depth : 1,
   };

   /* Determine the copy formats. */
   VkFormat src_format = get_copy_format(src_image, &region->srcSubresource);
   VkFormat dst_format = get_copy_format(dst_image, &region->dstSubresource);

   const uint32_t dst_queue_mask = radv_image_queue_family_mask(dst_image, cmd_buffer->qf);
   const bool dst_compressed =
      radv_layout_dcc_compressed(device, dst_image, region->dstSubresource.mipLevel, dst_image_layout, dst_queue_mask);
   const uint32_t src_queue_mask = radv_image_queue_family_mask(src_image, cmd_buffer->qf);
   const bool src_compressed =
      radv_layout_dcc_compressed(device, src_image, region->srcSubresource.mipLevel, src_image_layout, src_queue_mask);

   if (!src_compressed || radv_dcc_formats_sign_compatible(pdev->info.gfx_level, src_format, dst_format)) {
      src_format = dst_format;
   } else {
      /* If the formats are DCC-incompatible, prefer to make dst incompatible, so that src can stay compressed. */
      dst_format = src_format;
   }

   /* Select a compatible color format for color<->depth/stencil copies. */
   if (vk_format_is_color(src_image->vk.format) && vk_format_is_depth_or_stencil(dst_image->vk.format)) {
      src_format = radv_get_compat_color_ds_format(src_image->vk.format);
   } else if (vk_format_is_depth_or_stencil(src_image->vk.format) && vk_format_is_color(dst_image->vk.format)) {
      dst_format = radv_get_compat_color_ds_format(dst_image->vk.format);
   }

   out->dst_needs_dcc_decompress =
      dst_compressed && !radv_dcc_formats_sign_compatible(pdev->info.gfx_level, dst_image->vk.format, dst_format);

   /* This is only needed for color->Z/S copies where src must use a Z/S-compatible format. */
   out->src_needs_dcc_decompress =
      src_compressed && !radv_dcc_formats_sign_compatible(pdev->info.gfx_level, src_image->vk.format, src_format);

   out->src_format = src_format;
   out->dst_format = dst_format;
}

static void
gfx_copy_image(struct radv_cmd_buffer *cmd_buffer, struct radv_image *src_image, VkImageLayout src_image_layout,
               struct radv_image *dst_image, VkImageLayout dst_image_layout, const VkImageCopy2 *region)
{
   struct radv_copy_info info;

   get_copy_info(cmd_buffer, src_image, dst_image, src_image_layout, dst_image_layout, region, &info);

   const VkOffset3D dst_offset_el = info.dst_offset;
   const VkOffset3D src_offset_el = info.src_offset;
   const VkExtent3D img_extent_el = info.src_extent;

   /* Determine the layer range. */
   unsigned layer_count = vk_image_subresource_layer_count(&src_image->vk, &region->srcSubresource);
   unsigned src_layer = region->srcSubresource.baseArrayLayer;
   unsigned dst_layer = region->dstSubresource.baseArrayLayer;

   if (src_image->vk.image_type == VK_IMAGE_TYPE_3D) {
      src_layer = src_offset_el.z;
      layer_count = img_extent_el.depth;
   }

   if (dst_image->vk.image_type == VK_IMAGE_TYPE_3D)
      dst_layer = dst_offset_el.z;

   if (info.src_needs_dcc_decompress) {
      radv_describe_barrier_start(cmd_buffer, RGP_BARRIER_UNKNOWN_REASON);
      radv_decompress_dcc(cmd_buffer, src_image,
                          &(VkImageSubresourceRange){
                             .aspectMask = region->srcSubresource.aspectMask,
                             .baseMipLevel = region->srcSubresource.mipLevel,
                             .levelCount = 1,
                             .baseArrayLayer = src_layer,
                             .layerCount = layer_count,
                          });
      radv_describe_barrier_end(cmd_buffer);
   }

   /* DCC decompression is done by radv_meta_fixup_dst_metadata for compute when image stores with DCC
    * are unsupported and when the DCC formats are incompatible.
    */
   if (info.dst_needs_dcc_decompress) {
      radv_describe_barrier_start(cmd_buffer, RGP_BARRIER_UNKNOWN_REASON);
      radv_decompress_dcc(cmd_buffer, dst_image,
                          &(VkImageSubresourceRange){
                             .aspectMask = region->dstSubresource.aspectMask,
                             .baseMipLevel = region->dstSubresource.mipLevel,
                             .levelCount = 1,
                             .baseArrayLayer = dst_layer,
                             .layerCount = layer_count,
                          });
      radv_describe_barrier_end(cmd_buffer);
   }

   /* Create blit surfaces */
   struct radv_meta_blit2d_surf b_src =
      radv_blit_surf_for_image_level_layer(src_image, src_image_layout, &region->srcSubresource);

   struct radv_meta_blit2d_surf b_dst =
      radv_blit_surf_for_image_level_layer(dst_image, dst_image_layout, &region->dstSubresource);

   b_src.layer = src_layer;
   b_dst.layer = dst_layer;

   b_src.format = info.src_format;
   b_dst.format = info.dst_format;

   b_src.disable_compression = info.src_needs_dcc_decompress;
   b_dst.disable_compression = info.dst_needs_dcc_decompress;

   for (unsigned layer = 0; layer < layer_count; layer++) {
      radv_gfx_copy_image(cmd_buffer, &b_src, &b_dst, &src_offset_el, &dst_offset_el, &img_extent_el);

      b_src.layer++;
      b_dst.layer++;
   }
}

static bool
compute_or_transfer_copy_image(struct radv_cmd_buffer *cmd_buffer, struct radv_image *src_image,
                               struct radv_image *dst_image, const VkCopyImageInfo2 *pCopyImageInfo)
{
   const struct radv_device *device = radv_cmd_buffer_device(cmd_buffer);
   const struct radv_physical_device *pdev = radv_device_physical(device);

   /* The list of remaining regions to execute, so that SDMA can execute what's supported and the rest is
    * left for compute.
    */
   const unsigned num_regions = pCopyImageInfo->regionCount;
   unsigned num_remaining_regions = num_regions;
   STACK_ARRAY(BITSET_WORD, remaining_regions, BITSET_WORDS(num_regions));

   if (!remaining_regions) {
      vk_command_buffer_set_error(&cmd_buffer->vk, VK_ERROR_OUT_OF_HOST_MEMORY);
      return true;
   }

   /* Note that BITSET_FOREACH_SET ignores the padding bits, so setting them to 1 is fine. */
   memset(remaining_regions, 0xff, BITSET_BYTES(num_regions));

   /* Execute SDMA copies. */
   if (cmd_buffer->qf == RADV_QUEUE_TRANSFER) {
      for (unsigned i = 0; i < num_regions; i++) {
         const VkImageCopy2 *vk_region = &pCopyImageInfo->pRegions[i];

         if (radv_sdma_supports_image(cmd_buffer, src_image, pCopyImageInfo->srcImageLayout, &vk_region->srcSubresource,
                                      false) &&
             radv_sdma_supports_image(cmd_buffer, dst_image, pCopyImageInfo->dstImageLayout, &vk_region->dstSubresource,
                                      true)) {
            transfer_copy_image(cmd_buffer, src_image, pCopyImageInfo->srcImageLayout, dst_image,
                                pCopyImageInfo->dstImageLayout, vk_region);
            BITSET_CLEAR(remaining_regions, i);
            num_remaining_regions--;
         }
      }

      /* All is done or ACE can't be initialized. */
      if (!num_remaining_regions || !radv_gang_init(cmd_buffer)) {
         STACK_ARRAY_FINISH(remaining_regions);
         return true;
      }

      /* SDMA doesn't support some copies. Let's execute them on ACE. */
      if (radv_flush_gang_leader_semaphore(cmd_buffer)) {
         radv_wait_gang_leader(cmd_buffer);
         cmd_buffer->gang.flush_bits |= AC_BARRIER_INV_L2;
      }

      radv_gang_cache_flush(cmd_buffer);
   }

   /* We need to convert all copy info into our own regions. */
   STACK_ARRAY(struct radv_meta_cs_blit_region, regions, num_remaining_regions);
   if (!regions) {
      vk_command_buffer_set_error(&cmd_buffer->vk, VK_ERROR_OUT_OF_HOST_MEMORY);

      STACK_ARRAY_FINISH(remaining_regions);
      return true;
   }

   /* Gather all regions for compute. If SDMA executed, these are the regions it didn't support. */
   unsigned num = 0;
   unsigned i;
   BITSET_FOREACH_SET (i, remaining_regions, num_regions) {
      const VkImageCopy2 *vk_region = &pCopyImageInfo->pRegions[i];
      struct radv_copy_info info;

      get_copy_info(cmd_buffer, src_image, dst_image, pCopyImageInfo->srcImageLayout, pCopyImageInfo->dstImageLayout,
                    vk_region, &info);

      regions[num] = (struct radv_meta_cs_blit_region){
         .src_aspect = vk_region->srcSubresource.aspectMask,
         .dst_aspect = vk_region->dstSubresource.aspectMask,
         .src_format = info.src_format,
         .dst_format = info.dst_format,
         .src_level = vk_region->srcSubresource.mipLevel,
         .dst_level = vk_region->dstSubresource.mipLevel,
         .src_offset = info.src_offset,
         .dst_offset = info.dst_offset,
         .src_extent = (VkOffset3D){info.src_extent.width, info.src_extent.height, info.src_extent.depth},
         .dst_extent = (VkOffset3D){info.dst_extent.width, info.dst_extent.height, info.dst_extent.depth},
      };

      if (src_image->vk.image_type != VK_IMAGE_TYPE_3D) {
         regions[num].src_offset.z = vk_region->srcSubresource.baseArrayLayer;
         regions[num].src_extent.z = vk_image_subresource_layer_count(&src_image->vk, &vk_region->srcSubresource);
      }

      if (dst_image->vk.image_type != VK_IMAGE_TYPE_3D) {
         regions[num].dst_offset.z = vk_region->dstSubresource.baseArrayLayer;
         regions[num].dst_extent.z = vk_image_subresource_layer_count(&dst_image->vk, &vk_region->dstSubresource);
      }

      num++;
   }

   const struct radv_meta_cs_blit_info info = {
      .src_image = src_image,
      .dst_image = dst_image,
      .src_layout = pCopyImageInfo->srcImageLayout,
      .dst_layout = pCopyImageInfo->dstImageLayout,
      .src_stencil_layout = pCopyImageInfo->srcImageLayout,
      .dst_stencil_layout = pCopyImageInfo->dstImageLayout,
      .dst_needs_metadata_consistent_codepath = true,
      .num_regions = num,
      .regions = regions,
      .check_dcc_format_compatibility = true,
   };

   bool success = radv_meta_cs_blit_execute(cmd_buffer, &info);

   /* We can only return a failure on a gfx queue because it has a draw-based fallback. All other
    * queues should always return success.
    */
   if (!success && cmd_buffer->qf != RADV_QUEUE_GENERAL && pdev->info.gfx_level <= GFX10_3 &&
       dst_image->vk.samples > 1 && vk_format_is_depth_or_stencil(dst_image->vk.format)) {
      /* MSAA Z/S image stores are unsupported by GFX6-10.3. A failure here would use the draw-based path
       * on compute and transfer queues and emit draw packets, so report success because a usable fallback
       * path doesn't exist.
       *
       * Only VKD3D-Proton hits this case. MSAA Z/S copies are forbidden on compute and transfer queues
       * in VK.
       */
      success = true;
   }
   assert(success || cmd_buffer->qf == RADV_QUEUE_GENERAL);

   STACK_ARRAY_FINISH(regions);
   STACK_ARRAY_FINISH(remaining_regions);
   return success;
}

static bool
radv_copy_pvrtc1_image(struct radv_cmd_buffer *cmd_buffer, struct radv_image *src, VkImageLayout src_layout,
                       struct radv_image *dst, VkImageLayout dst_layout, const VkImageCopy2 *region)
{
   const struct radv_device *device = radv_cmd_buffer_device(cmd_buffer);
   const struct radv_physical_device *pdev = radv_device_physical(device);
   const bool src_pvrtc = radv_xclipse_pvrtc1_format(pdev, src->vk.format);
   const bool dst_pvrtc = radv_xclipse_pvrtc1_format(pdev, dst->vk.format);
   if (!src_pvrtc && !dst_pvrtc)
      return false;

   const unsigned src_mip = region->srcSubresource.mipLevel;
   const unsigned dst_mip = region->dstSubresource.mipLevel;
   const unsigned src_ww = src_pvrtc ? vk_format_get_blockwidth(src->vk.format) : 1;
   const unsigned dst_ww = dst_pvrtc ? vk_format_get_blockwidth(dst->vk.format) : 1;
   const unsigned src_nx = src_pvrtc ? MAX2(DIV_ROUND_UP(u_minify(src->vk.extent.width, src_mip), src_ww), 2) : 0;
   const unsigned dst_nx = dst_pvrtc ? MAX2(DIV_ROUND_UP(u_minify(dst->vk.extent.width, dst_mip), dst_ww), 2) : 0;
   unsigned cols = DIV_ROUND_UP(region->extent.width, src_ww);
   unsigned rows = DIV_ROUND_UP(region->extent.height, src_pvrtc ? 4 : 1);
   if (src_pvrtc && dst_pvrtc && region->srcOffset.x == 0 && region->dstOffset.x == 0 &&
       region->extent.width == u_minify(src->vk.extent.width, src_mip) &&
       region->extent.width == u_minify(dst->vk.extent.width, dst_mip))
      cols = MAX2(cols, 2);
   if (src_pvrtc && dst_pvrtc && region->srcOffset.y == 0 && region->dstOffset.y == 0 &&
       region->extent.height == u_minify(src->vk.extent.height, src_mip) &&
       region->extent.height == u_minify(dst->vk.extent.height, dst_mip))
      rows = MAX2(rows, 2);
   const VkImageSubresourceLayers *sub = src_pvrtc ? &region->srcSubresource : &region->dstSubresource;
   const unsigned layers = vk_image_subresource_layer_count(src_pvrtc ? &src->vk : &dst->vk, sub);
   const VkAddressCopyFlagsKHR src_flags = radv_get_copy_flags_from_bo(src->bindings[0].bo);
   const VkAddressCopyFlagsKHR dst_flags = radv_get_copy_flags_from_bo(dst->bindings[0].bo);
   for (unsigned layer = 0; layer < layers; ++layer) {
      for (unsigned row = 0; row < rows; ++row) {
         uint64_t src_va = 0, dst_va = 0;
         if (src_pvrtc)
            src_va = src->bindings[0].addr + src->pvrtc_mip_offsets[src_mip] +
                     (region->srcSubresource.baseArrayLayer + layer) * src->pvrtc_layer_stride +
                     ((uint64_t)(region->srcOffset.y / 4 + row) * src_nx + region->srcOffset.x / src_ww) * 8;
         if (dst_pvrtc)
            dst_va = dst->bindings[0].addr + dst->pvrtc_mip_offsets[dst_mip] +
                     (region->dstSubresource.baseArrayLayer + layer) * dst->pvrtc_layer_stride +
                     ((uint64_t)(region->dstOffset.y / 4 + row) * dst_nx + region->dstOffset.x / dst_ww) * 8;
         if (src_pvrtc && dst_pvrtc) {
            radv_copy_memory(cmd_buffer, src_va, dst_va, (uint64_t)cols * 8, src_flags, dst_flags);
         } else {
            struct radv_image *other = src_pvrtc ? dst : src;
            VkImageSubresourceLayers other_sub = src_pvrtc ? region->dstSubresource : region->srcSubresource;
            VkOffset3D offset = src_pvrtc ? region->dstOffset : region->srcOffset;
            offset.y += row;
            if (other->vk.image_type == VK_IMAGE_TYPE_3D)
               offset.z += layer;
            else
               other_sub.baseArrayLayer += layer;
            other_sub.layerCount = 1;
            const VkDeviceMemoryImageCopyKHR copy = {
               .sType = VK_STRUCTURE_TYPE_DEVICE_MEMORY_IMAGE_COPY_KHR,
               .addressRange = {.address = src_pvrtc ? src_va : dst_va, .size = (uint64_t)cols * 8},
               .imageSubresource = other_sub, .imageOffset = offset, .imageExtent = {cols, 1, 1},
               .imageLayout = src_pvrtc ? dst_layout : src_layout,
            };
            if (src_pvrtc)
               gfx_or_compute_copy_memory_to_image(cmd_buffer, src_flags, other, &copy, true);
            else
               compute_copy_image_to_memory(cmd_buffer, dst_flags, other, &copy);
         }
      }
   }
   if (dst_pvrtc)
      radv_meta_decode_pvrtc1(cmd_buffer, dst, &region->dstSubresource);
   return true;
}

/* Handle compact BC7 images before generic code can address the absent raw plane. */
static bool
radv_copy_compact_bc7(struct radv_cmd_buffer *cmd, struct radv_image *src, VkImageLayout src_layout,
                      struct radv_image *dst, VkImageLayout dst_layout, const VkImageCopy2 *region)
{
   if (!src->xclipse_bc7_astc_only && !dst->xclipse_bc7_astc_only)
      return false;
   if (cmd->qf == RADV_QUEUE_TRANSFER) {
      vk_command_buffer_set_error(&cmd->vk, VK_ERROR_FORMAT_NOT_SUPPORTED);
      return true;
   }
   const unsigned tile = src->xclipse_bc7_astc_only ? vk_format_get_blockwidth(src->planes[1].format) : 4;
   /* Aligned BC7-to-BC7 copies transfer the ASTC carrier without another encode. */
   if (src->xclipse_bc7_astc_only && dst->xclipse_bc7_astc_only &&
       tile == vk_format_get_blockwidth(dst->planes[1].format) &&
       !(region->srcOffset.x % tile) && !(region->srcOffset.y % tile) &&
       !(region->dstOffset.x % tile) && !(region->dstOffset.y % tile) &&
       (!(region->extent.width % tile) ||
        (region->srcOffset.x + region->extent.width == u_minify(src->vk.extent.width, region->srcSubresource.mipLevel) &&
         region->dstOffset.x + region->extent.width == u_minify(dst->vk.extent.width, region->dstSubresource.mipLevel))) &&
       (!(region->extent.height % tile) ||
        (region->srcOffset.y + region->extent.height == u_minify(src->vk.extent.height, region->srcSubresource.mipLevel) &&
         region->dstOffset.y + region->extent.height == u_minify(dst->vk.extent.height, region->dstSubresource.mipLevel)))) {
      const VkOffset3D extent = {
         DIV_ROUND_UP(region->extent.width, tile), DIV_ROUND_UP(region->extent.height, tile),
         vk_image_subresource_layer_count(&src->vk, &region->srcSubresource),
      };
      const struct radv_meta_cs_blit_region blit = {
         .src_aspect = VK_IMAGE_ASPECT_PLANE_1_BIT,
         .dst_aspect = VK_IMAGE_ASPECT_PLANE_1_BIT,
         .src_format = VK_FORMAT_R32G32B32A32_UINT,
         .dst_format = VK_FORMAT_R32G32B32A32_UINT,
         .src_level = region->srcSubresource.mipLevel,
         .dst_level = region->dstSubresource.mipLevel,
         .src_offset = {region->srcOffset.x / tile, region->srcOffset.y / tile, region->srcSubresource.baseArrayLayer},
         .dst_offset = {region->dstOffset.x / tile, region->dstOffset.y / tile, region->dstSubresource.baseArrayLayer},
         .src_extent = extent,
         .dst_extent = extent,
      };
      const struct radv_meta_cs_blit_info info = {
         .src_image = src,
         .dst_image = dst,
         .src_layout = src_layout,
         .dst_layout = dst_layout,
         .num_regions = 1,
         .regions = &blit,
      };
      cmd->state.flush_bits |= AC_BARRIER_SYNC_CS | AC_BARRIER_WB_L2 | AC_BARRIER_INV_L2 | AC_BARRIER_INV_VMEM;
      if (!radv_meta_cs_blit_execute(cmd, &info)) {
         vk_command_buffer_set_error(&cmd->vk, VK_ERROR_FORMAT_NOT_SUPPORTED);
         return true;
      }
      quasar_meta_finish_bc_upload(cmd, dst, 1);
      return true;
   }
   struct radv_device *device = radv_cmd_buffer_device(cmd);
   const uint32_t capacity = 256 * 1024;
   if (!cmd->xclipse_bc7_copy_temp) {
      VkResult result = radv_bo_create(device, &cmd->vk.base, capacity, 4096, RADEON_DOMAIN_VRAM,
         RADEON_FLAG_NO_CPU_ACCESS | RADEON_FLAG_NO_INTERPROCESS_SHARING, RADV_BO_PRIORITY_SCRATCH,
         0, true, &cmd->xclipse_bc7_copy_temp);
      if (result != VK_SUCCESS) {
         vk_command_buffer_set_error(&cmd->vk, result);
         return true;
      }
   }
   radv_cs_add_buffer(device->ws, cmd->cs->b, cmd->xclipse_bc7_copy_temp);
   const uint64_t address = radv_buffer_get_va(cmd->xclipse_bc7_copy_temp);
   const unsigned sbw = vk_format_get_blockwidth(src->vk.format), sbh = vk_format_get_blockheight(src->vk.format);
   const unsigned dbw = vk_format_get_blockwidth(dst->vk.format), dbh = vk_format_get_blockheight(dst->vk.format);
   const unsigned cols = DIV_ROUND_UP(region->extent.width, sbw);
   const unsigned rows = DIV_ROUND_UP(region->extent.height, sbh);
   /* Align stripes to the carrier footprints when capacity permits. */
   unsigned stripe_rows = capacity / (cols * 16);
   const unsigned src_rows = src->xclipse_bc7_astc_only ? vk_format_get_blockheight(src->planes[1].format) / 4 : 1;
   const unsigned dst_rows = dst->xclipse_bc7_astc_only ? vk_format_get_blockheight(dst->planes[1].format) / 4 : 1;
   const unsigned multiple = src_rows == dst_rows ? src_rows : src_rows * dst_rows;
   if (stripe_rows >= multiple) stripe_rows -= stripe_rows % multiple;
   if (!stripe_rows) {
      vk_command_buffer_set_error(&cmd->vk, VK_ERROR_OUT_OF_DEVICE_MEMORY);
      return true;
   }
   unsigned layers = src->vk.image_type == VK_IMAGE_TYPE_3D ? region->extent.depth :
      vk_image_subresource_layer_count(&src->vk, &region->srcSubresource);
   for (unsigned layer = 0; layer < layers; ++layer) {
      for (unsigned row = 0; row < rows; row += stripe_rows) {
         const unsigned n = MIN2(rows - row, stripe_rows);
         VkDeviceMemoryImageCopyKHR a = {.sType = VK_STRUCTURE_TYPE_DEVICE_MEMORY_IMAGE_COPY_KHR,
            .addressRange = {.address = address, .size = capacity}, .imageSubresource = region->srcSubresource,
            .imageLayout = src_layout, .imageOffset = region->srcOffset,
            .imageExtent = {region->extent.width, MIN2(n * sbh, region->extent.height - row * sbh), 1}};
         a.imageSubresource.layerCount = 1;
         if (src->vk.image_type == VK_IMAGE_TYPE_3D) a.imageOffset.z += layer;
         else a.imageSubresource.baseArrayLayer += layer;
         a.imageOffset.y += row * sbh;
         cmd->state.flush_bits |= AC_BARRIER_SYNC_CS | AC_BARRIER_WB_L2 | AC_BARRIER_INV_L2 | AC_BARRIER_INV_VMEM;
         compute_copy_image_to_memory(cmd, 0, src, &a);
         cmd->state.flush_bits |= AC_BARRIER_SYNC_CS | AC_BARRIER_WB_L2 | AC_BARRIER_INV_L2 | AC_BARRIER_INV_VMEM;
         VkDeviceMemoryImageCopyKHR b = a;
         b.imageSubresource = region->dstSubresource;
         b.imageSubresource.layerCount = 1;
         b.imageLayout = dst_layout; b.imageOffset = region->dstOffset;
         if (dst->vk.image_type == VK_IMAGE_TYPE_3D) b.imageOffset.z += layer;
         else b.imageSubresource.baseArrayLayer += layer;
         b.imageOffset.y += row * dbh;
         b.imageExtent.width = cols * dbw;
         b.imageExtent.height = n * dbh;
         const VkExtent3D dst_level = vk_image_mip_level_extent(&dst->vk, region->dstSubresource.mipLevel);
         b.imageExtent.width = MIN2(b.imageExtent.width, dst_level.width - b.imageOffset.x);
         b.imageExtent.height = MIN2(b.imageExtent.height, dst_level.height - b.imageOffset.y);
         if (!quasar_meta_upload_bc_region(cmd, dst, &b, 0, gfx_or_compute_copy_memory_to_image))
            gfx_or_compute_copy_memory_to_image(cmd, 0, dst, &b, true);
      }
   }
   return true;
}

static void
radv_CmdCopyImage2_impl(VkCommandBuffer commandBuffer, const VkCopyImageInfo2 *pCopyImageInfo)
{
   VK_FROM_HANDLE(radv_cmd_buffer, cmd_buffer, commandBuffer);
   VK_FROM_HANDLE(radv_image, src_image, pCopyImageInfo->srcImage);
   VK_FROM_HANDLE(radv_image, dst_image, pCopyImageInfo->dstImage);
   struct radv_device *device = radv_cmd_buffer_device(cmd_buffer);
   const struct radv_physical_device *pdev = radv_device_physical(device);
   /* Raw blocks that an earlier copy of this recording read out of an aliased BCn image are already
    * in carrier form. Copying them back into an aliased image must not decode them a second time. */
   const bool carrier_blocks = dst_image->xclipse_bc_alias && !radv_is_format_emulated(pdev, src_image->vk.format) &&
      p_atomic_read(&src_image->xclipse_carrier_epoch) == cmd_buffer->state.xclipse_copy_epoch &&
      src_image->xclipse_carrier_format == dst_image->planes[1].format;

   radv_suspend_conditional_rendering(cmd_buffer);

   radv_meta_begin(cmd_buffer);

   if (src_image->xclipse_bc7_astc_only || dst_image->xclipse_bc7_astc_only ||
       radv_xclipse_pvrtc1_format(pdev, src_image->vk.format) ||
       radv_xclipse_pvrtc1_format(pdev, dst_image->vk.format)) {
      for (unsigned r = 0; r < pCopyImageInfo->regionCount; r++) {
         const VkImageCopy2 *region = &pCopyImageInfo->pRegions[r];
         if (radv_copy_compact_bc7(cmd_buffer, src_image, pCopyImageInfo->srcImageLayout,
                                  dst_image, pCopyImageInfo->dstImageLayout, region) ||
             radv_copy_pvrtc1_image(cmd_buffer, src_image, pCopyImageInfo->srcImageLayout,
                                   dst_image, pCopyImageInfo->dstImageLayout, region))
            continue;

         VkCopyImageInfo2 copy = *pCopyImageInfo;
         copy.regionCount = 1;
         copy.pRegions = region;
         if (!compute_or_transfer_copy_image(cmd_buffer, src_image, dst_image, &copy))
            gfx_copy_image(cmd_buffer, src_image, copy.srcImageLayout, dst_image, copy.dstImageLayout, region);
      }
   } else if (!compute_or_transfer_copy_image(cmd_buffer, src_image, dst_image, pCopyImageInfo)) {
      assert(cmd_buffer->qf == RADV_QUEUE_GENERAL);

      for (unsigned r = 0; r < pCopyImageInfo->regionCount; r++) {
         gfx_copy_image(cmd_buffer, src_image, pCopyImageInfo->srcImageLayout, dst_image,
                        pCopyImageInfo->dstImageLayout, &pCopyImageInfo->pRegions[r]);
      }
   }

   if (!src_image->xclipse_bc7_astc_only && !dst_image->xclipse_bc7_astc_only &&
       radv_is_format_emulated(pdev, dst_image->vk.format) && cmd_buffer->qf != RADV_QUEUE_TRANSFER) {
      cmd_buffer->state.flush_bits |= AC_BARRIER_SYNC_CS | AC_BARRIER_SYNC_PS |
                                      radv_src_access_flush(cmd_buffer, VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT,
                                                            VK_ACCESS_2_TRANSFER_WRITE_BIT, 0, dst_image, NULL) |
                                      radv_dst_access_flush(cmd_buffer, VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT,
                                                            VK_ACCESS_2_TRANSFER_READ_BIT, 0, dst_image, NULL);

      const enum quasar_texture_decoder decoder = radv_format_decoder(dst_image->vk.format);
      for (unsigned r = 0; r < pCopyImageInfo->regionCount; r++) {
         VkExtent3D dst_extent = pCopyImageInfo->pRegions[r].extent;

         /* The Vulken spec 1.4.347 says:
          *
          * "VUID-VkCopyImageInfo2-srcImage-09247
          *  If the VkFormat of each of srcImage and dstImage is a compressed image format, the
          *  formats must have the same texel block extent"
          */
         if (vk_format_is_compressed(src_image->vk.format) != vk_format_is_compressed(dst_image->vk.format)) {
            dst_extent.width = dst_extent.width / vk_format_get_blockwidth(src_image->vk.format) *
                               vk_format_get_blockwidth(dst_image->vk.format);
            dst_extent.height = dst_extent.height / vk_format_get_blockheight(src_image->vk.format) *
                                vk_format_get_blockheight(dst_image->vk.format);
         }
         switch (decoder) {
         case QUASAR_DECODE_ASTC:
            radv_meta_decode_astc(cmd_buffer, dst_image, pCopyImageInfo->dstImageLayout,
                                  &pCopyImageInfo->pRegions[r].dstSubresource, pCopyImageInfo->pRegions[r].dstOffset,
                                  dst_extent);
            break;
         case QUASAR_DECODE_BC:
            if (!(dst_image->xclipse_bc_alias && (src_image->xclipse_bc_alias || carrier_blocks)))
               quasar_meta_decode_bc(cmd_buffer, dst_image, pCopyImageInfo->dstImageLayout,
                                    &pCopyImageInfo->pRegions[r].dstSubresource,
                                    pCopyImageInfo->pRegions[r].dstOffset, dst_extent);
            break;
         case QUASAR_DECODE_ETC:
            radv_meta_decode_etc(cmd_buffer, dst_image, pCopyImageInfo->dstImageLayout,
                                 &pCopyImageInfo->pRegions[r].dstSubresource, pCopyImageInfo->pRegions[r].dstOffset,
                                 dst_extent);
            break;
         }
      }

      /* Once for the whole run of decodes, not once per region. */
      if (decoder == QUASAR_DECODE_BC)
         quasar_meta_finish_bc_upload(cmd_buffer, dst_image, pCopyImageInfo->regionCount);
   }

   if (!radv_is_format_emulated(pdev, dst_image->vk.format)) {
      if (src_image->xclipse_bc_alias && cmd_buffer->qf != RADV_QUEUE_TRANSFER) {
         dst_image->xclipse_carrier_format = src_image->planes[1].format;
         p_atomic_set(&dst_image->xclipse_carrier_epoch, cmd_buffer->state.xclipse_copy_epoch);
      } else if (p_atomic_read(&dst_image->xclipse_carrier_epoch)) {
         p_atomic_set(&dst_image->xclipse_carrier_epoch, 0);
      }
   }

   radv_xclipse_rgb96_refresh(cmd_buffer, dst_image);
   radv_meta_end(cmd_buffer);

   radv_resume_conditional_rendering(cmd_buffer);
}

VKAPI_ATTR void VKAPI_CALL
radv_CmdCopyMemoryIndirectKHR(VkCommandBuffer commandBuffer, const VkCopyMemoryIndirectInfoKHR *pCopyMemoryIndirectInfo)
{
   VK_FROM_HANDLE(radv_cmd_buffer, cmd_buffer, commandBuffer);

   if (!pCopyMemoryIndirectInfo->copyCount)
      return;

   assert(!(pCopyMemoryIndirectInfo->copyAddressRange.address & 3));
   assert(!(pCopyMemoryIndirectInfo->copyAddressRange.stride & 3));
   assert(pCopyMemoryIndirectInfo->copyAddressRange.stride >= sizeof(VkCopyMemoryIndirectCommandKHR));
   assert(pCopyMemoryIndirectInfo->copyCount <=
          (pCopyMemoryIndirectInfo->copyAddressRange.size / pCopyMemoryIndirectInfo->copyAddressRange.stride));

   radv_suspend_conditional_rendering(cmd_buffer);

   radv_meta_begin(cmd_buffer);

   radv_compute_copy_memory_indirect(cmd_buffer, pCopyMemoryIndirectInfo);

   radv_meta_end(cmd_buffer);

   radv_resume_conditional_rendering(cmd_buffer);
}

VKAPI_ATTR void VKAPI_CALL
radv_CmdCopyMemoryIndirectNV(VkCommandBuffer commandBuffer, VkDeviceAddress copyBufferAddress,
                             uint32_t copyCount, uint32_t stride)
{
   const VkCopyMemoryIndirectInfoKHR info = {
      .sType = VK_STRUCTURE_TYPE_COPY_MEMORY_INDIRECT_INFO_KHR,
      .copyCount = copyCount,
      .copyAddressRange = {.address = copyBufferAddress, .size = (uint64_t)copyCount * stride, .stride = stride},
   };
   radv_CmdCopyMemoryIndirectKHR(commandBuffer, &info);
}

VKAPI_ATTR void VKAPI_CALL
radv_CmdCopyMemoryToImageIndirectNV(VkCommandBuffer commandBuffer, VkDeviceAddress copyBufferAddress,
                                    uint32_t copyCount, uint32_t stride, VkImage dstImage,
                                    VkImageLayout dstImageLayout, const VkImageSubresourceLayers *pImageSubresources)
{
   const VkCopyMemoryToImageIndirectInfoKHR info = {
      .sType = VK_STRUCTURE_TYPE_COPY_MEMORY_TO_IMAGE_INDIRECT_INFO_KHR,
      .copyCount = copyCount,
      .copyAddressRange = {.address = copyBufferAddress, .size = (uint64_t)copyCount * stride, .stride = stride},
      .dstImage = dstImage,
      .dstImageLayout = dstImageLayout,
      .pImageSubresources = pImageSubresources,
   };
   radv_CmdCopyMemoryToImageIndirectKHR(commandBuffer, &info);
}

VKAPI_ATTR void VKAPI_CALL
radv_CmdCopyMemoryToImageIndirectKHR(VkCommandBuffer commandBuffer,
                                     const VkCopyMemoryToImageIndirectInfoKHR *pCopyMemoryToImageIndirectInfo)
{
   VK_FROM_HANDLE(radv_cmd_buffer, cmd_buffer, commandBuffer);
   VK_FROM_HANDLE(radv_image, dst_image, pCopyMemoryToImageIndirectInfo->dstImage);
   const struct radv_device *device = radv_cmd_buffer_device(cmd_buffer);
   const struct radv_physical_device *pdev = radv_device_physical(device);

   if (!pCopyMemoryToImageIndirectInfo->copyCount)
      return;

   radv_suspend_conditional_rendering(cmd_buffer);

   radv_meta_begin(cmd_buffer);

   const bool use_compute =
      cmd_buffer->qf == RADV_QUEUE_COMPUTE || !radv_image_is_renderable(dst_image) ||
      ((pdev->drirc.performance.image_meta_path == RADV_IMAGE_META_PATH_COMPUTE ||
        pdev->drirc.performance.image_meta_path == RADV_IMAGE_META_PATH_FAST_CLEAR_ELSE_COMPUTE) &&
       !vk_format_is_depth_or_stencil(dst_image->vk.format));
   if (use_compute) {
      radv_compute_copy_memory_to_image_indirect(cmd_buffer, pCopyMemoryToImageIndirectInfo);
   } else {
      radv_gfx_copy_memory_to_image_indirect(cmd_buffer, pCopyMemoryToImageIndirectInfo);
   }

   if (radv_is_format_emulated(pdev, dst_image->vk.format)) {
      cmd_buffer->state.flush_bits |= (use_compute ? AC_BARRIER_SYNC_CS : AC_BARRIER_SYNC_PS) |
                                      radv_src_access_flush(cmd_buffer, VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT,
                                                            VK_ACCESS_TRANSFER_WRITE_BIT, 0, dst_image, NULL) |
                                      radv_dst_access_flush(cmd_buffer, VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT,
                                                            VK_ACCESS_TRANSFER_READ_BIT, 0, dst_image, NULL);

      const enum util_format_layout format_layout = radv_format_description(dst_image->vk.format)->layout;
      assert(format_layout == UTIL_FORMAT_LAYOUT_ETC);

      radv_meta_decode_etc_indirect(cmd_buffer, pCopyMemoryToImageIndirectInfo);
   }

   radv_xclipse_rgb96_refresh(cmd_buffer, dst_image);
   radv_meta_end(cmd_buffer);

   radv_resume_conditional_rendering(cmd_buffer);
}

VKAPI_ATTR void VKAPI_CALL
radv_CmdCopyBufferToImage2(VkCommandBuffer commandBuffer, const VkCopyBufferToImageInfo2 *pCopyBufferToImageInfo)
{
   radv_CmdCopyBufferToImage2_impl(commandBuffer, pCopyBufferToImageInfo);
   if (radv_cmd_buffer_device(radv_cmd_buffer_from_handle(commandBuffer))->xclipse_wt) {
      VK_FROM_HANDLE(radv_image, image, pCopyBufferToImageInfo->dstImage);
      radv_xclipse_wt_record(radv_cmd_buffer_from_handle(commandBuffer), RADV_XCLIPSE_WT_COPY_TO_IMAGE, image->bindings[0].addr, image->bindings[0].addr >> 32, image->size);
   }
}

VKAPI_ATTR void VKAPI_CALL
radv_CmdCopyImageToBuffer2(VkCommandBuffer commandBuffer, const VkCopyImageToBufferInfo2 *pCopyImageToBufferInfo)
{
   radv_CmdCopyImageToBuffer2_impl(commandBuffer, pCopyImageToBufferInfo);
   if (radv_cmd_buffer_device(radv_cmd_buffer_from_handle(commandBuffer))->xclipse_wt) {
      VK_FROM_HANDLE(radv_buffer, buffer, pCopyImageToBufferInfo->dstBuffer);
      const uint64_t va = vk_buffer_address(&buffer->vk, pCopyImageToBufferInfo->regionCount ? pCopyImageToBufferInfo->pRegions[0].bufferOffset : 0);
      radv_xclipse_wt_record(radv_cmd_buffer_from_handle(commandBuffer), RADV_XCLIPSE_WT_COPY_TO_BUFFER, va, va >> 32, pCopyImageToBufferInfo->regionCount);
   }
}

VKAPI_ATTR void VKAPI_CALL
radv_CmdCopyImage2(VkCommandBuffer commandBuffer, const VkCopyImageInfo2 *pCopyImageInfo)
{
   radv_CmdCopyImage2_impl(commandBuffer, pCopyImageInfo);
   if (radv_cmd_buffer_device(radv_cmd_buffer_from_handle(commandBuffer))->xclipse_wt) {
      VK_FROM_HANDLE(radv_image, image, pCopyImageInfo->dstImage);
      radv_xclipse_wt_record(radv_cmd_buffer_from_handle(commandBuffer), RADV_XCLIPSE_WT_COPY_IMAGE, image->bindings[0].addr, image->bindings[0].addr >> 32, image->size);
   }
}
