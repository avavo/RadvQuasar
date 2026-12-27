/* SPDX-License-Identifier: MIT */
#ifndef QUASAR_ANDROID_LAYOUT_H
#define QUASAR_ANDROID_LAYOUT_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

struct quasar_android_plane {
   uint64_t offset;
   uint64_t stride;
   uint64_t size;
};

struct quasar_android_layout {
   uint32_t width;
   uint32_t height;
   uint32_t hal_format;
   uint32_t plane_count;
   struct quasar_android_plane planes[2];
};

int quasar_android_parse_samsung(const int32_t *words, size_t word_count,
                                unsigned fd_count, uint64_t allocation_bytes,
                                unsigned bytes_per_pixel,
                                struct quasar_android_layout *layout);
uint64_t quasar_android_infer_stride(const int32_t *words, size_t word_count,
                                    unsigned fd_count, uint64_t allocation_bytes,
                                    uint32_t width, uint32_t height,
                                    unsigned bytes_per_pixel);
int quasar_android_resolve_samsung_rgb_linear(const int32_t *words, size_t word_count, unsigned fd_count,
                                              uint64_t allocation_bytes, uint32_t width, uint32_t height,
                                              uint32_t stride_pixels, struct quasar_android_layout *layout);
int quasar_android_resolve_linear(const int32_t *words, size_t word_count, unsigned fd_count,
                                  uint64_t allocation_bytes, uint32_t width, uint32_t height,
                                  unsigned bytes_per_pixel, struct quasar_android_layout *layout);

#ifdef __cplusplus
}
#endif
#endif
