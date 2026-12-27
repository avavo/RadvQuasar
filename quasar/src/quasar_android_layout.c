/*
 * Copyright 2026 Quasar
 * SPDX-License-Identifier: MIT
 */
#include "quasar_android_layout.h"
#include <errno.h>
#include <limits.h>
#include <stdbool.h>
#include <string.h>

static uint64_t
quasar_handle_u64(const int32_t *words, size_t index)
{
   uint64_t value = (uint32_t)words[index + 1];
   return (value << 32) | (uint32_t)words[index];
}

static bool
quasar_checked_product(uint64_t a, uint64_t b, uint64_t *result)
{
   if (b && a > UINT64_MAX / b)
      return false;
   *result = a * b;
   return true;
}

int
quasar_android_parse_samsung_yuv(const int32_t *words, size_t count, unsigned fd_count,
                                  const uint64_t *fd_sizes, struct quasar_android_layout *layout)
{
   if (!words || !fd_sizes || !layout || !fd_count || fd_count > 3 || count > 4096)
      return -EINVAL;
   /* Samsung's two observed native-handle revisions. Offsets are relative to
    * the dma-buf containing the plane, including when that offset is zero. */
   static const struct { unsigned magic, width, format, tiling, planes, buffers, first; } schemas[] = {
      {5, 30, 37, 38, 39, 40, 41}, {11, 54, 61, 62, 63, 64, 65},
   };
   for (unsigned s = 0; s < sizeof(schemas) / sizeof(schemas[0]); ++s) {
      const unsigned first = schemas[s].first;
      if (count <= schemas[s].magic || (uint32_t)words[schemas[s].magic] != 0x59700795u)
         continue;
      if (count < first || words[schemas[s].tiling] != 1 ||
          words[schemas[s].width] <= 0 || words[schemas[s].width + 1] <= 0)
         return -EINVAL;
      const uint32_t format = (uint32_t)words[schemas[s].format];
      const unsigned planes = format == 0x105 || format == 0x36 ? 2 : format == 0x32315659u ? 3 : 0;
      const int buffers = words[schemas[s].buffers];
      if (!planes || words[schemas[s].planes] != (int)planes ||
          (buffers != 1 && buffers != (int)planes) || (unsigned)buffers > fd_count ||
          count < first + planes * 10)
         return -EINVAL;
      struct quasar_android_layout result = {.width = (uint32_t)words[schemas[s].width],
         .height = (uint32_t)words[schemas[s].width + 1], .hal_format = format, .plane_count = planes};
      if ((result.width | result.height) & 1)
         return -EINVAL;
      for (unsigned p = 0; p < planes; ++p) {
         const unsigned field = first + p * 10, fd = buffers > 1 ? p : 0;
         struct quasar_android_plane *dst = &result.planes[p];
         dst->size = quasar_handle_u64(words, field);
         dst->offset = quasar_handle_u64(words, field + 2);
         dst->stride = quasar_handle_u64(words, field + 4);
         dst->fd_index = fd;
         const uint64_t rows = p ? result.height / 2 : result.height;
         const uint64_t row_bytes = format == 0x36 ? (uint64_t)result.width * 2 :
                                    format == 0x32315659u && p ? result.width / 2 : result.width;
         uint64_t required;
         if (!dst->stride || dst->stride < row_bytes || dst->stride > INT32_MAX || dst->offset > INT32_MAX ||
             !quasar_checked_product(dst->stride, rows, &required) || dst->size < required ||
             !fd_sizes[fd] || dst->offset > fd_sizes[fd] || dst->size > fd_sizes[fd] - dst->offset)
            return -EINVAL;
         for (unsigned prev = 0; prev < p; ++prev) {
            const struct quasar_android_plane *other = &result.planes[prev];
            if (other->fd_index == fd && dst->offset < other->offset + other->size &&
                other->offset < dst->offset + dst->size)
               return -EINVAL;
         }
      }
      *layout = result;
      return 0;
   }
   return -ENOENT;
}

int
quasar_android_parse_samsung(const int32_t *words, size_t word_count,
                            unsigned fd_count, uint64_t allocation_bytes,
                            unsigned bytes_per_pixel,
                            struct quasar_android_layout *layout)
{
   if (!words || !layout || word_count < 6 || word_count > 4096 ||
       (uint32_t)words[5] != 0x59700795u)
      return -ENOENT;
   if (!fd_count || fd_count > 3 || word_count < 51 || words[30] <= 0 || words[31] <= 0)
      return -EINVAL;

   struct quasar_android_layout decoded = {
      .width = (uint32_t)words[30],
      .height = (uint32_t)words[31],
      .hal_format = (uint32_t)words[37],
      .plane_count = (uint32_t)words[39],
   };
   bool p010 = decoded.hal_format == 0x36;
   if (decoded.plane_count != (p010 ? 2u : 1u) ||
       (p010 && ((decoded.width | decoded.height) & 1)) ||
       (p010 && (word_count < 61 || !allocation_bytes)))
      return -EINVAL;

   for (unsigned plane = 0; plane < decoded.plane_count; plane++) {
      size_t field = 41 + plane * 10;
      struct quasar_android_plane *dst = &decoded.planes[plane];
      dst->size = quasar_handle_u64(words, field);
      dst->offset = quasar_handle_u64(words, field + 2);
      dst->stride = quasar_handle_u64(words, field + 4);
      if (!p010) {
         uint64_t pixels = (uint32_t)words[35];
         if (words[35] <= 0 || pixels < decoded.width)
            return -EINVAL;
         if (!dst->stride) {
            uint64_t bpp = bytes_per_pixel;
            if (!bpp) {
               uint64_t area;
               if (!quasar_checked_product(quasar_handle_u64(words, field + 6),
                                           quasar_handle_u64(words, field + 8), &area) ||
                   !area || dst->size % area)
                  return -EINVAL;
               bpp = dst->size / area;
            }
            if (!quasar_checked_product(pixels, bpp, &dst->stride))
               return -EINVAL;
         }
      }
      uint64_t occupied;
      uint64_t rows = p010 && plane ? decoded.height / 2 : decoded.height;
      if (!dst->stride || dst->stride > INT32_MAX || dst->offset > INT32_MAX ||
          (!p010 && bytes_per_pixel && dst->stride < (uint64_t)decoded.width * bytes_per_pixel) ||
          (p010 && (dst->stride < (uint64_t)decoded.width * 2 || (dst->stride & 1))) ||
          !quasar_checked_product(dst->stride, rows, &occupied) || dst->size < occupied ||
          (allocation_bytes && (dst->offset > allocation_bytes || dst->size > allocation_bytes - dst->offset)))
         return -EINVAL;
      if (plane && dst->offset < decoded.planes[0].offset + decoded.planes[0].size)
         return -EINVAL;
   }
   *layout = decoded;
   return 0;
}

uint64_t
quasar_android_infer_stride(const int32_t *words, size_t word_count,
                           unsigned fd_count, uint64_t allocation_bytes,
                           uint32_t width, uint32_t height,
                           unsigned bytes_per_pixel)
{
   if (!words || !width || !height || !bytes_per_pixel || !allocation_bytes ||
       fd_count > word_count || word_count > 4096)
      return 0;
   /* A Samsung layout-2 handle describes tiled/compressed storage. A stride
    * alone cannot establish a linear layout, even if the allocation fits.
    * Check both handle revisions before trying any generic stride inference.
    */
   if ((word_count > 38 && (uint32_t)words[5] == 0x59700795u && words[38] == 2) ||
       (word_count > 62 && (uint32_t)words[11] == 0x59700795u && words[62] == 2))
      return 0;
   struct quasar_android_layout layout;
   if (!quasar_android_parse_samsung(words, word_count, fd_count, allocation_bytes,
                                    bytes_per_pixel, &layout) &&
       layout.width == width && layout.height == height && layout.plane_count == 1)
      return layout.planes[0].stride;

   const int32_t *metadata = words + fd_count;
   size_t count = word_count - fd_count;
   uint64_t selected = 0;
   for (size_t dimensions = 0; dimensions + 1 < count; dimensions++) {
      if ((uint32_t)metadata[dimensions] != width || (uint32_t)metadata[dimensions + 1] != height)
         continue;
      size_t end = dimensions + 10 < count - 1 ? dimensions + 10 : count - 1;
      for (size_t candidate = dimensions + 2; candidate < end; candidate++) {
         if (metadata[candidate] <= 0 || metadata[candidate + 1] <= 0 ||
             (uint32_t)metadata[candidate] < width || (uint32_t)metadata[candidate + 1] < height)
            continue;
         uint64_t row, bytes;
         if (!quasar_checked_product((uint32_t)metadata[candidate], bytes_per_pixel, &row) ||
             !quasar_checked_product(row, (uint32_t)metadata[candidate + 1], &bytes) ||
             bytes > allocation_bytes || bytes > INT32_MAX)
            continue;
         bool corroborated = false;
         for (size_t i = 0; i < count; i++)
            corroborated |= metadata[i] > 0 && (uint64_t)metadata[i] == bytes;
         if (corroborated) {
            if (selected && selected != row)
               return 0;
            selected = row;
         }
      }
   }
   return selected;
}

/* Accept only the Samsung RGB handle layout we can validate. A generic
 * stride guess cannot establish that an imported image is linear. */
int
quasar_android_resolve_samsung_rgb_linear(const int32_t *words, size_t word_count, unsigned fd_count,
                                         uint64_t allocation_bytes, uint32_t width, uint32_t height,
                                         uint32_t stride_pixels, struct quasar_android_layout *layout)
{
   struct quasar_android_layout parsed;
   if (!layout || !words || fd_count != 1 || !allocation_bytes ||
       quasar_android_parse_samsung(words, word_count, fd_count, allocation_bytes, 4, &parsed) ||
       (parsed.hal_format != 1 && parsed.hal_format != 2) ||
       parsed.width != width || parsed.height != height || parsed.plane_count != 1 ||
       parsed.planes[0].offset ||
       quasar_android_infer_stride(words, word_count, fd_count, allocation_bytes, width, height, 4) !=
          parsed.planes[0].stride ||
       (stride_pixels && (uint64_t)stride_pixels * 4 != parsed.planes[0].stride))
      return -EINVAL;
   *layout = parsed;
   return 0;
}

int
quasar_android_resolve_linear(const int32_t *words, size_t word_count, unsigned fd_count,
                              uint64_t allocation_bytes, uint32_t width, uint32_t height,
                              unsigned bytes_per_pixel, struct quasar_android_layout *layout)
{
   if (!layout || !fd_count) return -EINVAL;
   uint64_t stride = quasar_android_infer_stride(words, word_count, fd_count, allocation_bytes,
                                                width, height, bytes_per_pixel);
   uint64_t bytes;
   if (!stride || !quasar_checked_product(stride, height, &bytes) || bytes > allocation_bytes)
      return -EINVAL;
   *layout = (struct quasar_android_layout){.width = width, .height = height, .plane_count = 1,
                                           .planes = {{.stride = stride, .size = bytes}}};
   return 0;
}
