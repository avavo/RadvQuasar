/* SPDX-License-Identifier: MIT */
#ifndef QUASAR_META_BC_H
#define QUASAR_META_BC_H
struct radv_cmd_buffer;
struct radv_image;
void quasar_meta_decode_bc(struct radv_cmd_buffer *cmd_buffer, struct radv_image *image, VkImageLayout layout,
                          const VkImageSubresourceLayers *subresource, VkOffset3D offset, VkExtent3D extent);
#endif
