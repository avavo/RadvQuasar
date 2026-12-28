/* SPDX-License-Identifier: MIT */
#ifdef NDEBUG
#undef NDEBUG
#endif
#include <assert.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>

enum { VK_SUCCESS = 0, VK_ERROR_INVALID_EXTERNAL_HANDLE = -1,
       VK_EXTERNAL_MEMORY_HANDLE_TYPE_OPAQUE_FD_BIT = 1,
       VK_EXTERNAL_MEMORY_HANDLE_TYPE_DMA_BUF_BIT_EXT = 2,
       VK_IMAGE_TILING_DRM_FORMAT_MODIFIER_EXT = 3 };
struct bo { bool live; };
struct image { unsigned plane_count; struct { unsigned format, samples, tiling; } vk; };
struct memory { struct bo *bo; struct image *image; struct { int unused; } vk; };
struct import_info { unsigned handleType; int fd; };
struct allocation { unsigned memoryTypeIndex; };
struct radeon_bo_metadata { int value; };
struct radv_image_create_info { bool no_metadata_planes; struct radeon_bo_metadata *bo_metadata; };
struct winsys { bool (*buffer_get_metadata)(struct winsys *, struct bo *, struct radeon_bo_metadata *); };
struct device { struct winsys *ws; };
struct physical { unsigned memory_flags[1]; };

static struct bo object;
static unsigned destroys, layouts;
static bool metadata_ok, layout_ok, import_ok;

static bool
get_metadata(struct winsys *ws, struct bo *bo, struct radeon_bo_metadata *metadata)
{
   (void)ws;
   assert(bo->live);
   if (metadata_ok)
      metadata->value = 42;
   return metadata_ok;
}

static int
radv_bo_from_fd(struct device *device, int fd, unsigned flags, unsigned priority,
                struct memory *mem, void *size)
{
   (void)device; (void)fd; (void)flags; (void)priority; (void)size;
   if (!import_ok)
      return VK_ERROR_INVALID_EXTERNAL_HANDLE;
   object.live = true;
   mem->bo = &object;
   return VK_SUCCESS;
}

static bool
vk_format_is_depth_or_stencil(unsigned format)
{
   (void)format;
   return false;
}

static int
radv_image_create_layout(struct device *device, struct radv_image_create_info info,
                         void *a, void *b, struct image *image)
{
   (void)device; (void)a; (void)b; (void)image;
   assert(info.no_metadata_planes && info.bo_metadata->value == 42);
   layouts++;
   return layout_ok ? VK_SUCCESS : VK_ERROR_INVALID_EXTERNAL_HANDLE;
}

static void
release_memory(struct memory *mem)
{
   if (mem->bo) {
      assert(mem->bo->live);
      mem->bo->live = false;
      destroys++;
      mem->bo = NULL;
   }
}

static int
run_import(void)
{
   struct winsys ws = {get_metadata};
   struct device dev = {&ws}, *device = &dev;
   struct physical phys = {{0}}, *pdev = &phys;
   struct image image = {1, {0, 1, 0}};
   struct memory storage = {NULL, &image, {0}}, *mem = &storage;
   struct import_info input = {VK_EXTERNAL_MEMORY_HANDLE_TYPE_DMA_BUF_BIT_EXT, 0}, *import_info = &input;
   struct allocation allocation = {0}, *pAllocateInfo = &allocation;
   unsigned flags = 0, priority = 0;
   int result;
   /* The included production branch jumps to the common failure path. */
#include "tested_import_path.inc"
   release_memory(mem);
   return result;
fail:
   release_memory(mem);
   return result;
}

int
main(void)
{
   import_ok = false; metadata_ok = true; layout_ok = true;
   assert(run_import() != VK_SUCCESS && destroys == 0 && layouts == 0);
   import_ok = true; metadata_ok = false;
   assert(run_import() != VK_SUCCESS && destroys == 1 && layouts == 0);
   metadata_ok = true; layout_ok = false;
   assert(run_import() != VK_SUCCESS && destroys == 2 && layouts == 1);
   layout_ok = true;
   assert(run_import() == VK_SUCCESS && destroys == 3 && layouts == 2);
   puts("import_cleanup_host=PASS");
   return 0;
}
