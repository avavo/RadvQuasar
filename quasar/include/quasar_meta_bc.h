/* SPDX-License-Identifier: MIT */
#ifndef QUASAR_META_BC_H
#define QUASAR_META_BC_H
struct radv_cmd_buffer;
struct radv_image;
typedef void (*quasar_bc_raw_copy)(struct radv_cmd_buffer *, VkAddressCopyFlagsKHR,
                                  struct radv_image *, const VkDeviceMemoryImageCopyKHR *, bool);
bool quasar_meta_upload_bc_region(struct radv_cmd_buffer *cmd_buffer, struct radv_image *image,
                                 const VkDeviceMemoryImageCopyKHR *region, VkAddressCopyFlagsKHR flags,
                                 quasar_bc_raw_copy copy);
void quasar_meta_decode_bc(struct radv_cmd_buffer *cmd_buffer, struct radv_image *image, VkImageLayout layout,
                          const VkImageSubresourceLayers *subresource, VkOffset3D offset, VkExtent3D extent);
void quasar_meta_decode_bc_buffer(struct radv_cmd_buffer *cmd_buffer, struct radv_image *image, VkImageLayout layout,
   const VkImageSubresourceLayers *subresource, VkOffset3D offset, VkExtent3D extent,
   uint64_t address, uint32_t row_texels, uint32_t height_texels);
void quasar_meta_finish_bc_upload(struct radv_cmd_buffer *cmd_buffer, struct radv_image *image, uint32_t regions);
void quasar_meta_resolve_bc_upload(struct radv_cmd_buffer *cmd_buffer);
void quasar_meta_readback_bc7(struct radv_cmd_buffer *cmd_buffer, struct radv_image *image,
                             const VkDeviceMemoryImageCopyKHR *region);
#endif
