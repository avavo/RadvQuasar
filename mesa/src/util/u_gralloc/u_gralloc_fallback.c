/*
 * Mesa 3-D graphics library
 *
 * Copyright © 2021, Google Inc.
 * SPDX-License-Identifier: MIT
 */

#include "u_gralloc_internal.h"
#include "quasar_android_layout.h"

#include <hardware/gralloc.h>

#include "drm-uapi/drm_fourcc.h"
#include "util/log.h"
#include "util/macros.h"
#include "util/u_memory.h"

#include <dlfcn.h>
#include <errno.h>
#include <inttypes.h>
#include <linux/dma-buf.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <sys/system_properties.h>

struct fallback_gralloc {
   struct u_gralloc base;
   gralloc_module_t *gralloc_module;
};

/* returns # of fds, and by reference the actual fds */
static unsigned
get_native_buffer_fds(const native_handle_t *handle, int fds[3])
{
   if (!handle || handle->numFds < 0 || handle->numFds > 3)
      return 0;

   /*
    * Various gralloc implementations exist, but the dma-buf fd tends
    * to be first. Access it directly to avoid a dependency on specific
    * gralloc versions.
    */
   for (int i = 0; i < handle->numFds; i++)
      fds[i] = handle->data[i];

   return handle->numFds;
}

#ifdef QUASAR_GRALLOC_LAYOUT
#define SEC_GRALLOC_MAGIC 0x59700795
#define SEC_HND_PLANE_INTS 10

struct sec_hnd_layout {
   int magic;
   int width, height;
   int stride;
   int alloc_format;
   int layout;
   int num_planes;
   int num_bufs;
   int plane0;
   int meta_end, meta_offset;
};

static const struct sec_hnd_layout sec_hnd_layouts[] = {
   /* Galaxy S22-S25 gralloc: Xclipse 920, 530, and 940. */
   {5, 30, 31, 35, 37, 38, 39, 40, 41, 81, 82},
   /* Galaxy S26 gralloc handle revision. */
   {11, 54, 55, 59, 61, 62, 63, 64, 65, 165, 166},
};

static bool
quasar_gralloc_tlou_diag_enabled(void)
{
   static int enabled = -1;
   if (enabled < 0) {
      char value[PROP_VALUE_MAX] = {0};
      enabled = __system_property_get("debug.quasar_tlou_diag", value) > 0 && value[0] == '1';
   }
   return enabled;
}

static const struct sec_hnd_layout *
sec_hnd_layout_of(const native_handle_t *handle)
{
   if (!handle || handle->numFds < 1 || handle->numInts < 0)
      return NULL;

   for (unsigned i = 0; i < ARRAY_SIZE(sec_hnd_layouts); i++) {
      const struct sec_hnd_layout *layout = &sec_hnd_layouts[i];
      const int needed = MAX2(layout->plane0 + SEC_HND_PLANE_INTS, layout->meta_offset + 1);
      if (handle->numFds + handle->numInts >= needed &&
          (uint32_t)handle->data[layout->magic] == SEC_GRALLOC_MAGIC)
         return layout;
   }
   return NULL;
}

/* AMD modifier for Samsung's Xclipse 940 SW_4KB_R_X surface without DCC.
 * The hardware applies the pipe XOR; the fields pass RADV's validation. */
#define SEC_MOD_4K_R_X \
   (AMD_FMT_MOD | AMD_FMT_MOD_SET(TILE_VERSION, AMD_FMT_MOD_TILE_VER_GFX10_RBPLUS) | \
    AMD_FMT_MOD_SET(TILE, 23) | AMD_FMT_MOD_SET(PIPE_XOR_BITS, 2) | AMD_FMT_MOD_SET(PACKERS, 1))
#define SEC_MOD_64K_R_X \
   (AMD_FMT_MOD | AMD_FMT_MOD_SET(TILE_VERSION, AMD_FMT_MOD_TILE_VER_GFX10_RBPLUS) | \
    AMD_FMT_MOD_SET(TILE, AMD_FMT_MOD_TILE_GFX9_64K_R_X) | AMD_FMT_MOD_SET(PIPE_XOR_BITS, 2) | \
    AMD_FMT_MOD_SET(PACKERS, 1))

static bool
sec_soc_is_920(void)
{
   static int cached = -1;
   if (cached < 0) {
      char value[PROP_VALUE_MAX] = {0};
      __system_property_get("ro.soc.model", value);
      cached = !strcmp(value, "s5e9925") || !strcmp(value, "s5e9965");
   }
   return cached;
}

static bool
sec_soc_supports_layout2(void)
{
   char value[PROP_VALUE_MAX] = {0};
   if (__system_property_get("ro.soc.model", value) <= 0)
      return false;

   /* Tiled/DCC geometry is known for these generations; do not let Xclipse
    * 540 (s5e8855) inherit the 940 import path. */
   return !strcmp(value, "s5e9925") || !strcmp(value, "s5e9965") || !strcmp(value, "s5e9945");
}

static uint64_t
sec_hnd_u64(const native_handle_t *handle, int index)
{
   return (uint64_t)(uint32_t)handle->data[index] |
          ((uint64_t)(uint32_t)handle->data[index + 1] << 32);
}

/* Layout-2 buffers start with DCC fast-clear keys, which Samsung's compositor
 * displays as black. RADV writes uncompressed pixels, so set each DCC key to
 * 0xff before exposing the imported image. */
static bool
sec_mark_uncompressed(const struct sec_hnd_layout *layout, const native_handle_t *handle)
{
   const uint64_t start = (uint32_t)handle->data[layout->meta_offset];
   const uint64_t end = (uint32_t)handle->data[layout->meta_end];
   const int fd = handle->data[0];
   if (end <= start || fd < 0)
      return false;

   const off_t size = lseek(fd, 0, SEEK_END);
   lseek(fd, 0, SEEK_SET);
   if (size <= 0 || (uint64_t)size < end)
      return false;

   uint8_t *map = mmap(NULL, size, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
   if (map == MAP_FAILED)
      return false;

   struct dma_buf_sync sync = {DMA_BUF_SYNC_START | DMA_BUF_SYNC_RW};
   const int sync_start = ioctl(fd, DMA_BUF_IOCTL_SYNC, &sync);
   if (sync_start) {
      munmap(map, size);
      return false;
   }
   memset(map + start, 0xff, end - start);
   sync.flags = DMA_BUF_SYNC_END | DMA_BUF_SYNC_RW;
   const int sync_end = ioctl(fd, DMA_BUF_IOCTL_SYNC, &sync);
   munmap(map, size);

   if (quasar_gralloc_tlou_diag_enabled())
      mesa_logi("[Quasar-TLoU] DCC metadata reset: range=0x%llx..0x%llx fdSize=%lld sync=%d/%d\n",
                (unsigned long long)start, (unsigned long long)end, (long long)size,
                sync_start, sync_end);
   return sync_end == 0;
}

/* Decode Samsung single-plane RGB AHBs before the generic fallback. Xclipse
 * 940 layout 2 is AMD SW_4KB_R_X plus an appended DCC array, not linear. */
static int
samsung_gralloc_get_buffer_info(struct u_gralloc_buffer_handle *buffer,
                                struct u_gralloc_buffer_basic_info *out)
{
   const native_handle_t *handle = buffer->handle;
   const struct sec_hnd_layout *layout = sec_hnd_layout_of(handle);
   if (!layout)
      return -ENOENT;

   const int format = handle->data[layout->alloc_format];
   const int num_planes = handle->data[layout->num_planes];
   if (num_planes != 1 || is_hal_format_yuv(format) || format == 0x105 || format == 0x36) {
      if (handle->numFds > 3)
         return -EINVAL;
      uint64_t sizes[3] = {0};
      for (int i = 0; i < handle->numFds; ++i) {
         struct stat st;
         if (handle->data[i] < 0 || fstat(handle->data[i], &st) || st.st_size <= 0)
            return -EINVAL;
         sizes[i] = st.st_size;
      }
      struct quasar_android_layout yuv;
      int ret = quasar_android_parse_samsung_yuv(handle->data, handle->numFds + handle->numInts,
                                                handle->numFds, sizes, &yuv);
      if (ret)
         return ret == -ENOENT ? -EINVAL : ret;
      const uint32_t fourcc = yuv.hal_format == 0x105 ? DRM_FORMAT_NV12 :
                              yuv.hal_format == 0x36 ? DRM_FORMAT_P010 : DRM_FORMAT_YVU420;
      out->drm_fourcc = fourcc;
      out->modifier = DRM_FORMAT_MOD_LINEAR;
      out->num_planes = yuv.plane_count;
      for (unsigned i = 0; i < yuv.plane_count; ++i) {
         out->fds[i] = handle->data[yuv.planes[i].fd_index];
         out->offsets[i] = yuv.planes[i].offset;
         out->strides[i] = yuv.planes[i].stride;
      }
      return 0;
   }

   const int drm_fourcc = get_fourcc_from_hal_format(format);
   if (drm_fourcc == -1)
      return -EINVAL;

   const uint64_t width = (uint32_t)handle->data[layout->width];
   const uint64_t height = (uint32_t)handle->data[layout->height];
   const uint64_t pixel_stride = (uint32_t)handle->data[layout->stride];
   const uint64_t plane_size = sec_hnd_u64(handle, layout->plane0);
   const uint64_t offset = sec_hnd_u64(handle, layout->plane0 + 2);
   const uint64_t alloc_w = sec_hnd_u64(handle, layout->plane0 + 6);
   const uint64_t alloc_h = sec_hnd_u64(handle, layout->plane0 + 8);
   uint64_t stride = sec_hnd_u64(handle, layout->plane0 + 4);
   const unsigned bpp = get_hal_format_bpp(format);

   if (!stride && bpp)
      stride = pixel_stride * bpp;
   if (!stride && alloc_w && alloc_h && plane_size % (alloc_w * alloc_h) == 0)
      stride = pixel_stride * (plane_size / (alloc_w * alloc_h));

   if (!width || !height || pixel_stride < width || !stride || stride > INT32_MAX ||
       offset > INT32_MAX || plane_size < stride * height) {
      mesa_loge("Samsung gralloc: inconsistent handle format=0x%x %llux%llu stride=%llu size=%llu",
                format, (unsigned long long)width, (unsigned long long)height,
                (unsigned long long)stride, (unsigned long long)plane_size);
      return -EINVAL;
   }

   out->drm_fourcc = drm_fourcc;
   out->modifier = DRM_FORMAT_MOD_LINEAR;
   out->num_planes = 1;
   out->fds[0] = handle->data[0];
   out->offsets[0] = offset;
   out->strides[0] = stride;

   if (handle->data[layout->layout] == 2) {
      if (!sec_soc_supports_layout2())
         return -EOPNOTSUPP;
      /* The measured Xclipse 940 path is 4-byte RGB, 4 KB R_X tiles at the
       * pixel stride, with DCC metadata appended to the primary dma-buf. */
      const bool fits_4k = bpp == 4 && stride == pixel_stride * 4 && offset == 0 &&
                           pixel_stride % 32 == 0 &&
                           pixel_stride == ((width + 31) & ~31ull) &&
                           alloc_h == ((height + 31) & ~31ull);
      const bool fits_64k = bpp == 4 && stride == pixel_stride * 4 && offset == 0 &&
                            pixel_stride % 128 == 0 && alloc_h % 128 == 0 && alloc_h >= height;
      if (!fits_4k && !fits_64k) {
         if (quasar_gralloc_tlou_diag_enabled())
            mesa_loge("[Quasar-TLoU] unsupported Samsung layout=2 geometry %llux%llu "
                      "alloc=%llux%llu pixelStride=%llu byteStride=%llu\n",
                      (unsigned long long)width, (unsigned long long)height,
                      (unsigned long long)alloc_w, (unsigned long long)alloc_h,
                      (unsigned long long)pixel_stride, (unsigned long long)stride);
         return -EOPNOTSUPP;
      }

      const bool tiles_64k = fits_64k && (!fits_4k || sec_soc_is_920());
      out->modifier = tiles_64k ? SEC_MOD_64K_R_X : SEC_MOD_4K_R_X;
      if (!sec_mark_uncompressed(layout, handle))
         return -EOPNOTSUPP;

      if (quasar_gralloc_tlou_diag_enabled())
         mesa_logi("[Quasar-TLoU] Samsung layout=2 imported as %s modifier=0x%llx "
                   "extent=%llux%llu stride=%llu pixelStride=%llu\n",
                   tiles_64k ? "64K_R_X" : "4K_R_X", (unsigned long long)out->modifier,
                   (unsigned long long)width, (unsigned long long)height,
                   (unsigned long long)stride, (unsigned long long)pixel_stride);
   } else if (handle->data[layout->layout] != 1) {
      return -EOPNOTSUPP;
   }

   return 0;
}

static int
quasar_gralloc_buffer_layout(struct u_gralloc_buffer_handle *buffer,
                            struct u_gralloc_buffer_basic_info *info)
{
   const native_handle_t *handle = buffer->handle;
   if (!handle || handle->numFds < 0 || handle->numInts < 0)
      return -EINVAL;
   size_t count = (size_t)handle->numFds + (size_t)handle->numInts;
   struct stat allocation;
   uint64_t bytes = handle->numFds > 0 && !fstat(handle->data[0], &allocation) && allocation.st_size > 0 ?
      allocation.st_size : 0;
   struct quasar_android_layout layout;
   int result = quasar_android_parse_samsung(handle->data, count, handle->numFds, bytes,
                                             get_hal_format_bpp(buffer->hal_format), &layout);
   if (result)
      return result;
   /* Samsung's handle word 38 marks the GPU-only compressed/tiled allocation
    * (value 2). Its 16 KiB side FD carries layout metadata that this fallback
    * cannot bind or decode. Treating its pixel stride as DRM_FORMAT_MOD_LINEAR
    * makes RADV render into the wrong layout, which appears as a black surface.
    * Swapchain allocation requests CPU usage to force a linear handle; reject
    * any tiled handle that still reaches this generic importer. */
   if (count > 38 && handle->data[38] == 2) {
      mesa_loge("[Quasar-TLoU] rejecting Samsung compressed/tiled gralloc handle (data[38]=2); "
                "cannot import it as linear");
      return -EOPNOTSUPP;
   }
   if (layout.hal_format != 0x36 && is_hal_format_yuv(layout.hal_format))
      return -EINVAL;
   int format = layout.hal_format == 0x36 ? DRM_FORMAT_P010 : get_fourcc_from_hal_format(layout.hal_format);
   if (format == -1)
      return -EINVAL;
   memset(info, 0, sizeof(*info));
   info->drm_fourcc = format;
   info->modifier = DRM_FORMAT_MOD_LINEAR;
   info->num_planes = layout.plane_count;
   for (unsigned p = 0; p < layout.plane_count; p++) {
      info->fds[p] = handle->data[0];
      info->offsets[p] = layout.planes[p].offset;
      info->strides[p] = layout.planes[p].stride;
   }
   return 0;
}
#endif

static int
fallback_gralloc_get_yuv_info(struct u_gralloc *gralloc,
                              struct u_gralloc_buffer_handle *hnd,
                              struct u_gralloc_buffer_basic_info *out)
{
   struct fallback_gralloc *gr = (struct fallback_gralloc *)gralloc;
   gralloc_module_t *gr_mod = gr->gralloc_module;
   struct android_ycbcr ycbcr;
   int num_fds = 0;
   int fds[3];
   int ret;

   num_fds = get_native_buffer_fds(hnd->handle, fds);
   if (num_fds == 0)
      return -EINVAL;

   if (!gr_mod || !gr_mod->lock_ycbcr) {
      return -EINVAL;
   }

   memset(&ycbcr, 0, sizeof(ycbcr));
   ret = gr_mod->lock_ycbcr(gr_mod, hnd->handle, 0, 0, 0, 0, 0, &ycbcr);
   if (ret) {
      /* HACK: See native_window_buffer_get_buffer_info() and
       * https://issuetracker.google.com/32077885.*/
      if (hnd->hal_format == HAL_PIXEL_FORMAT_IMPLEMENTATION_DEFINED)
         return -EAGAIN;

      mesa_logw("gralloc->lock_ycbcr failed: %d", ret);
      return -EINVAL;
   }
   gr_mod->unlock(gr_mod, hnd->handle);

   ret = bufferinfo_from_ycbcr(&ycbcr, hnd, out);
   if (ret)
      return ret;

   /*
    * Since this is EGL_NATIVE_BUFFER_ANDROID don't assume that
    * the single-fd case cannot happen.  So handle eithe single
    * fd or fd-per-plane case:
    */
   if (num_fds == 1) {
      out->fds[1] = out->fds[0] = fds[0];
      if (out->num_planes == 3)
         out->fds[2] = fds[0];
   } else {
      assert(num_fds == out->num_planes);
      out->fds[0] = fds[0];
      out->fds[1] = fds[1];
      out->fds[2] = fds[2];
   }

   return 0;
}

static int
fallback_gralloc_get_buffer_info(struct u_gralloc *gralloc,
                                 struct u_gralloc_buffer_handle *hnd,
                                 struct u_gralloc_buffer_basic_info *out)
{
   int num_planes = 0;
   int drm_fourcc = 0;
   int stride = 0;

   if (hnd->handle->numFds == 0)
      return -EINVAL;

#ifdef QUASAR_GRALLOC_LAYOUT
   int samsung_ret = samsung_gralloc_get_buffer_info(hnd, out);
   if (samsung_ret != -ENOENT)
      return samsung_ret;

   int sec_ret = quasar_gralloc_buffer_layout(hnd, out);
   if (sec_ret != -ENOENT)
      return sec_ret;
#endif

   if (is_hal_format_yuv(hnd->hal_format)) {
      int ret = fallback_gralloc_get_yuv_info(gralloc, hnd, out);
      /*
       * HACK: https://issuetracker.google.com/32077885
       * There is no API available to properly query the
       * IMPLEMENTATION_DEFINED format. As a workaround we rely here on
       * gralloc allocating either an arbitrary YCbCr 4:2:0 or RGBX_8888, with
       * the latter being recognized by lock_ycbcr failing.
       */
      if (ret != -EAGAIN)
         return ret;
   }

   /*
    * Non-YUV formats could *also* have multiple planes, such as ancillary
    * color compression state buffer, but the rest of the code isn't ready
    * yet to deal with modifiers:
    */
   num_planes = 1;

   drm_fourcc = get_fourcc_from_hal_format(hnd->hal_format);
   if (drm_fourcc == -1) {
      mesa_loge("Failed to get drm_fourcc");
      return -EINVAL;
   }

   stride = hnd->pixel_stride * get_hal_format_bpp(hnd->hal_format);
   if (stride == 0) {
      mesa_loge("Failed to calcuulate stride");
      return -EINVAL;
   }

   out->drm_fourcc = drm_fourcc;
   out->modifier = DRM_FORMAT_MOD_INVALID;
   out->num_planes = num_planes;
   out->fds[0] = hnd->handle->data[0];
   out->strides[0] = stride;

#ifdef HAS_FREEDRENO
   uint32_t gmsm = ('g' << 24) | ('m' << 16) | ('s' << 8) | 'm';
   if (hnd->handle->numInts >= 2 && hnd->handle->data[hnd->handle->numFds] == gmsm) {
      /* This UBWC flag was introduced in a5xx. */
      bool ubwc = hnd->handle->data[hnd->handle->numFds + 1] & 0x08000000;
      out->modifier = ubwc ? DRM_FORMAT_MOD_QCOM_COMPRESSED : DRM_FORMAT_MOD_LINEAR;
   }
#endif

   return 0;
}

static int
destroy(struct u_gralloc *gralloc)
{
   struct fallback_gralloc *gr = (struct fallback_gralloc *)gralloc;
   if (gr->gralloc_module) {
      dlclose(gr->gralloc_module->common.dso);
   }

   FREE(gr);

   return 0;
}

struct u_gralloc *
u_gralloc_fallback_create()
{
   struct fallback_gralloc *gr = CALLOC_STRUCT(fallback_gralloc);
   int err = 0;

   err = hw_get_module(GRALLOC_HARDWARE_MODULE_ID,
                       (const hw_module_t **)&gr->gralloc_module);

   if (err) {
      mesa_logw(
         "No gralloc hwmodule detected (video buffers won't be supported)");
   } else if (!gr->gralloc_module->lock_ycbcr) {
      mesa_logw("Gralloc doesn't support lock_ycbcr (video buffers won't be "
                "supported)");
   }

   gr->base.ops.get_buffer_basic_info = fallback_gralloc_get_buffer_info;
   gr->base.ops.destroy = destroy;

   mesa_logi("Using fallback gralloc implementation");

   return &gr->base;
}
