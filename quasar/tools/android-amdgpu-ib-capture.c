/*
 * Minimal Android LD_PRELOAD helper for capturing AMDGPU command streams.
 *
 * This is intentionally independent of Mesa/libdrm.  It observes the stable
 * DRM UAPI at the ioctl/mmap boundary, associates GEM handles with their CPU
 * and GPU mappings, and copies every resolvable IB immediately before submit.
 * Set QUASAR_IB_CAPTURE_PREFIX to an absolute writable path, for example:
 *
 *   QUASAR_IB_CAPTURE_PREFIX=/data/local/tmp/stock-ib \
 *   LD_PRELOAD=/data/local/tmp/libquasar_ib_capture.so ./vktri-system system
 *
 * The output is <prefix>-NNNN.txt.  This utility is for bring-up evidence; it
 * does not alter ioctl arguments or command-buffer contents.
 */

#define _GNU_SOURCE

#include <dlfcn.h>
#include <errno.h>
#include <fcntl.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>

#include "drm-uapi/amdgpu_drm.h"

#define MAX_TRACKED_BOS 8192
#define MAX_TRACKED_FD_MAPS 8192

struct tracked_bo {
   /* GEM handles are per DRM fd; an ICD may open the device more than once. */
   int drm_fd;
   uint32_t handle;
   uint64_t size;
   uint64_t gpu_va;
   uint64_t gpu_size;
   uint64_t gpu_bo_offset;
   uint64_t mmap_offset;
   uint8_t *cpu;
   uint64_t cpu_size;
   int import_fd;
   bool live;
};

struct tracked_fd_map {
   int fd;
   uint8_t *cpu;
   uint64_t size;
   bool live;
};

static struct tracked_bo bos[MAX_TRACKED_BOS];
static struct tracked_fd_map fd_maps[MAX_TRACKED_FD_MAPS];
static int (*real_ioctl_fn)(int, int, ...);
static void *(*real_mmap_fn)(void *, size_t, int, int, int, off_t);
static int (*real_munmap_fn)(void *, size_t);
static unsigned capture_sequence;
static unsigned unmap_sequence;

static bool
is_amdgpu_ioctl(unsigned int request, unsigned command)
{
   return _IOC_TYPE(request) == DRM_IOCTL_BASE &&
          _IOC_NR(request) == DRM_COMMAND_BASE + command;
}

static void
resolve_symbols(void)
{
   if (!real_ioctl_fn)
      real_ioctl_fn = (int (*)(int, int, ...))dlsym(RTLD_NEXT, "ioctl");
   if (!real_mmap_fn)
      real_mmap_fn = (void *(*)(void *, size_t, int, int, int, off_t))dlsym(RTLD_NEXT, "mmap");
   if (!real_munmap_fn)
      real_munmap_fn = (int (*)(void *, size_t))dlsym(RTLD_NEXT, "munmap");
}

static struct tracked_bo *
find_bo(int drm_fd, uint32_t handle, bool allocate)
{
   struct tracked_bo *free_slot = NULL;

   for (unsigned i = 0; i < MAX_TRACKED_BOS; i++) {
      if (bos[i].live && bos[i].drm_fd == drm_fd && bos[i].handle == handle)
         return &bos[i];
      if (!bos[i].live && !free_slot)
         free_slot = &bos[i];
   }

   if (allocate && free_slot) {
      memset(free_slot, 0, sizeof(*free_slot));
      free_slot->drm_fd = drm_fd;
      free_slot->handle = handle;
      free_slot->live = true;
   }
   return allocate ? free_slot : NULL;
}

static struct tracked_bo *
find_bo_by_mmap_offset(int drm_fd, uint64_t offset)
{
   for (unsigned i = 0; i < MAX_TRACKED_BOS; i++) {
      if (bos[i].live && bos[i].drm_fd == drm_fd && bos[i].mmap_offset == offset)
         return &bos[i];
   }
   return NULL;
}

static struct tracked_bo *
find_bo_by_gpu_va(int drm_fd, uint64_t va, uint64_t bytes)
{
   for (unsigned i = 0; i < MAX_TRACKED_BOS; i++) {
      const struct tracked_bo *bo = &bos[i];
      if (!bo->live || bo->drm_fd != drm_fd || !bo->cpu || !bo->gpu_size)
         continue;
      if (va >= bo->gpu_va && bytes <= bo->gpu_size &&
          va - bo->gpu_va <= bo->gpu_size - bytes)
         return &bos[i];
   }
   return NULL;
}

static struct tracked_fd_map *
find_fd_map(int fd, bool allocate)
{
   struct tracked_fd_map *free_slot = NULL;

   for (unsigned i = 0; i < MAX_TRACKED_FD_MAPS; i++) {
      if (fd_maps[i].live && fd_maps[i].fd == fd)
         return &fd_maps[i];
      if (!fd_maps[i].live && !free_slot)
         free_slot = &fd_maps[i];
   }

   if (allocate && free_slot) {
      memset(free_slot, 0, sizeof(*free_slot));
      free_slot->fd = fd;
      free_slot->live = true;
   }
   return allocate ? free_slot : NULL;
}

static void
trace_event(const char *format, ...)
{
   const char *prefix = getenv("QUASAR_IB_CAPTURE_PREFIX");
   if (!prefix || !prefix[0])
      return;

   char path[512];
   snprintf(path, sizeof(path), "%s-events.txt", prefix);
   int fd = open(path, O_CREAT | O_APPEND | O_WRONLY | O_CLOEXEC, 0600);
   if (fd < 0)
      return;

   va_list ap;
   va_start(ap, format);
   vdprintf(fd, format, ap);
   va_end(ap);
   close(fd);
}

static void
capture_ib(int drm_fd, const struct drm_amdgpu_cs_chunk_ib *ib)
{
   const char *prefix = getenv("QUASAR_IB_CAPTURE_PREFIX");
   if (!prefix || !prefix[0])
      return;

   const uint64_t bytes = ib->ib_bytes;
   struct tracked_bo *bo = find_bo_by_gpu_va(drm_fd, ib->va_start, bytes);
   const unsigned sequence = __sync_fetch_and_add(&capture_sequence, 1);
   char path[512];
   snprintf(path, sizeof(path), "%s-%04u.txt", prefix, sequence);

   int fd = open(path, O_CREAT | O_TRUNC | O_WRONLY | O_CLOEXEC, 0600);
   if (fd < 0)
      return;

   dprintf(fd,
           "# quasar-amdgpu-ib-capture v1\n"
           "# sequence=%u va=0x%016llx bytes=%u flags=0x%x ip=%u instance=%u ring=%u\n",
           sequence, (unsigned long long)ib->va_start, ib->ib_bytes, ib->flags,
           ib->ip_type, ib->ip_instance, ib->ring);

   if (!bo) {
      dprintf(fd, "# unresolved=1\n");
      for (unsigned i = 0, emitted = 0; i < MAX_TRACKED_BOS && emitted < 128; i++) {
         if (!bos[i].live || bos[i].drm_fd != drm_fd || (!bos[i].gpu_size && !bos[i].cpu))
            continue;
         dprintf(fd,
                 "# bo handle=%u size=0x%llx gpu=0x%llx+0x%llx bo_off=0x%llx "
                 "mmap_off=0x%llx cpu=%p cpu_size=0x%llx import_fd=%d\n",
                 bos[i].handle, (unsigned long long)bos[i].size,
                 (unsigned long long)bos[i].gpu_va,
                 (unsigned long long)bos[i].gpu_size,
                 (unsigned long long)bos[i].gpu_bo_offset,
                 (unsigned long long)bos[i].mmap_offset, bos[i].cpu,
                 (unsigned long long)bos[i].cpu_size, bos[i].import_fd);
         emitted++;
      }
      close(fd);
      return;
   }

   const uint64_t bo_offset = bo->gpu_bo_offset + ib->va_start - bo->gpu_va;
   if (bo_offset > bo->cpu_size || bytes > bo->cpu_size - bo_offset) {
      dprintf(fd,
              "# unresolved=cpu-range handle=%u bo_offset=0x%llx cpu_size=0x%llx\n",
              bo->handle, (unsigned long long)bo_offset,
              (unsigned long long)bo->cpu_size);
      close(fd);
      return;
   }

   const uint32_t *dw = (const uint32_t *)(bo->cpu + bo_offset);
   dprintf(fd,
           "# resolved=1 handle=%u bo_offset=0x%llx bo_size=0x%llx cpu=%p\n",
           bo->handle, (unsigned long long)bo_offset,
           (unsigned long long)bo->size, bo->cpu);
   for (uint32_t i = 0; i < ib->ib_bytes / 4; i++)
      dprintf(fd, "%08x\n", dw[i]);

   close(fd);
}

static void
capture_mapped_bos(int drm_fd)
{
   const char *prefix = getenv("QUASAR_IB_CAPTURE_PREFIX");
   const char *enabled = getenv("QUASAR_IB_CAPTURE_BOS");
   if (!prefix || !prefix[0] || !enabled || !enabled[0] || !strcmp(enabled, "0"))
      return;

   for (unsigned i = 0; i < MAX_TRACKED_BOS; i++) {
      const struct tracked_bo *bo = &bos[i];
      if (!bo->live || bo->drm_fd != drm_fd || !bo->cpu || !bo->cpu_size || !bo->gpu_size)
         continue;

      uint64_t bytes = bo->size ? bo->size : bo->cpu_size;
      if (bytes > bo->cpu_size)
         bytes = bo->cpu_size;

      char path[512];
      snprintf(path, sizeof(path), "%s-bo-%04u-0x%llx.bin", prefix, bo->handle,
               (unsigned long long)bo->gpu_va);
      int out = open(path, O_CREAT | O_EXCL | O_WRONLY | O_CLOEXEC, 0600);
      if (out < 0)
         continue;

      uint64_t done = 0;
      while (done < bytes) {
         ssize_t written = write(out, bo->cpu + done, bytes - done);
         if (written <= 0)
            break;
         done += (uint64_t)written;
      }
      close(out);
      trace_event("capture_bo handle=%u gpu=0x%llx bytes=0x%llx written=0x%llx path=%s\n",
                  bo->handle, (unsigned long long)bo->gpu_va,
                  (unsigned long long)bytes, (unsigned long long)done, path);
   }
}

int
ioctl(int fd, int request, ...)
{
   va_list ap;
   va_start(ap, request);
   void *arg = va_arg(ap, void *);
   va_end(ap);

   resolve_symbols();
   if (!real_ioctl_fn) {
      errno = ENOSYS;
      return -1;
   }

   const unsigned int urequest = (unsigned int)request;

   uint32_t saved_handle = 0;
   uint64_t saved_size = 0, saved_domains = 0, saved_domain_flags = 0;
   if (is_amdgpu_ioctl(urequest, DRM_AMDGPU_GEM_MMAP)) {
      saved_handle = ((union drm_amdgpu_gem_mmap *)arg)->in.handle;
   } else if (is_amdgpu_ioctl(urequest, DRM_AMDGPU_GEM_CREATE)) {
      saved_size = ((union drm_amdgpu_gem_create *)arg)->in.bo_size;
      saved_domains = ((union drm_amdgpu_gem_create *)arg)->in.domains;
      saved_domain_flags = ((union drm_amdgpu_gem_create *)arg)->in.domain_flags;
   } else if (is_amdgpu_ioctl(urequest, DRM_AMDGPU_CS)) {
      union drm_amdgpu_cs *cs = arg;
      const uint64_t *chunk_ptrs = (const uint64_t *)(uintptr_t)cs->in.chunks;
      trace_event("cs_submit ctx=%u bo_list=%u chunks=%u flags=0x%x ib_sequence_start=%u\n",
                  cs->in.ctx_id, cs->in.bo_list_handle, cs->in.num_chunks,
                  cs->in.flags, capture_sequence);
      capture_mapped_bos(fd);
      for (uint32_t i = 0; i < cs->in.num_chunks; i++) {
         const struct drm_amdgpu_cs_chunk *chunk =
            (const struct drm_amdgpu_cs_chunk *)(uintptr_t)chunk_ptrs[i];
         if (chunk) {
            trace_event("cs_chunk index=%u id=%u length_dw=%u", i,
                        chunk->chunk_id, chunk->length_dw);
            if (chunk->chunk_id != AMDGPU_CHUNK_ID_IB && chunk->chunk_data) {
               const uint32_t *data = (const uint32_t *)(uintptr_t)chunk->chunk_data;
               for (uint32_t j = 0; j < chunk->length_dw && j < 8; j++)
                  trace_event(" word%u=0x%08x", j, data[j]);
            }
            trace_event("\n");
         }
         if (chunk && chunk->chunk_id == AMDGPU_CHUNK_ID_IB &&
             chunk->length_dw * 4 >= sizeof(struct drm_amdgpu_cs_chunk_ib)) {
            capture_ib(fd, (const struct drm_amdgpu_cs_chunk_ib *)(uintptr_t)chunk->chunk_data);
         }
      }
   }

   const int result = real_ioctl_fn(fd, request, arg);
   if (_IOC_TYPE(urequest) == DRM_IOCTL_BASE)
      trace_event("ioctl fd=%d request=0x%08x nr=0x%02x result=%d errno=%d\n",
                  fd, urequest, _IOC_NR(urequest), result, result ? errno : 0);
   if (result != 0)
      return result;

   if (is_amdgpu_ioctl(urequest, DRM_AMDGPU_GEM_CREATE)) {
      union drm_amdgpu_gem_create *create = arg;
      struct tracked_bo *bo = find_bo(fd, create->out.handle, true);
      if (bo)
         bo->size = saved_size;
      trace_event("create handle=%u size=0x%llx domains=0x%llx flags=0x%llx\n", create->out.handle,
                  (unsigned long long)saved_size, (unsigned long long)saved_domains,
                  (unsigned long long)saved_domain_flags);
   } else if (is_amdgpu_ioctl(urequest, DRM_AMDGPU_GEM_USERPTR)) {
      struct drm_amdgpu_gem_userptr *userptr = arg;
      struct tracked_bo *bo = find_bo(fd, userptr->handle, true);
      if (bo) {
         bo->size = userptr->size;
         bo->cpu = (uint8_t *)(uintptr_t)userptr->addr;
         bo->cpu_size = userptr->size;
      }
   } else if (is_amdgpu_ioctl(urequest, DRM_AMDGPU_GEM_MMAP)) {
      union drm_amdgpu_gem_mmap *map = arg;
      struct tracked_bo *bo = find_bo(fd, saved_handle, true);
      if (bo) {
         /* GEM_CLOSE is not tracked, so a closed BO keeps its fake offset, which the kernel hands
          * to the next BO it maps. The newest owner wins. */
         for (unsigned i = 0; i < MAX_TRACKED_BOS; i++) {
            if (&bos[i] != bo && bos[i].live && bos[i].drm_fd == fd &&
                bos[i].mmap_offset == map->out.addr_ptr)
               bos[i].live = false;
         }
         bo->mmap_offset = map->out.addr_ptr;
      }
      trace_event("gem_mmap handle=%u offset=0x%llx\n", saved_handle,
                  (unsigned long long)map->out.addr_ptr);
   } else if (is_amdgpu_ioctl(urequest, DRM_AMDGPU_GEM_VA)) {
      struct drm_amdgpu_gem_va *va = arg;
      struct tracked_bo *bo = find_bo(fd, va->handle, true);
      if (bo && va->operation == AMDGPU_VA_OP_MAP) {
         bo->gpu_va = va->va_address;
         bo->gpu_size = va->map_size;
         bo->gpu_bo_offset = va->offset_in_bo;
         trace_event("gem_va map handle=%u va=0x%llx offset=0x%llx size=0x%llx flags=0x%x\n",
                     va->handle, (unsigned long long)va->va_address,
                     (unsigned long long)va->offset_in_bo,
                     (unsigned long long)va->map_size, va->flags);
      } else if (bo && va->operation == AMDGPU_VA_OP_UNMAP) {
         bo->gpu_va = 0;
         bo->gpu_size = 0;
         bo->gpu_bo_offset = 0;
         trace_event("gem_va unmap handle=%u va=0x%llx size=0x%llx\n", va->handle,
                     (unsigned long long)va->va_address,
                     (unsigned long long)va->map_size);
      }
   } else if (urequest == DRM_IOCTL_PRIME_FD_TO_HANDLE) {
      struct drm_prime_handle *prime = arg;
      struct tracked_bo *bo = find_bo(fd, prime->handle, true);
      struct tracked_fd_map *fd_map = find_fd_map(prime->fd, false);
      if (bo) {
         bo->import_fd = prime->fd;
         if (fd_map) {
            bo->cpu = fd_map->cpu;
            bo->cpu_size = fd_map->size;
            if (!bo->size)
               bo->size = fd_map->size;
         }
      }
   }

   return result;
}

void *
mmap(void *addr, size_t length, int prot, int flags, int fd, off_t offset)
{
   resolve_symbols();
   if (!real_mmap_fn) {
      errno = ENOSYS;
      return MAP_FAILED;
   }

   void *result = real_mmap_fn(addr, length, prot, flags, fd, offset);
   if (result != MAP_FAILED) {
      struct tracked_fd_map *fd_map = find_fd_map(fd, true);
      if (fd_map) {
         fd_map->cpu = result;
         fd_map->size = length;
      }

      struct tracked_bo *bo = find_bo_by_mmap_offset(fd, (uint64_t)offset);
      if (bo) {
         bo->cpu = result;
         bo->cpu_size = length;
      }

      for (unsigned i = 0; i < MAX_TRACKED_BOS; i++) {
         if (bos[i].live && bos[i].import_fd == fd) {
            bos[i].cpu = result;
            bos[i].cpu_size = length;
            if (!bos[i].size)
               bos[i].size = length;
         }
      }
      trace_event("mmap fd=%d offset=0x%llx length=0x%zx result=%p\n", fd,
                  (unsigned long long)(uint64_t)offset, length, result);
   }
   return result;
}

int
munmap(void *addr, size_t length)
{
   resolve_symbols();
   if (!real_munmap_fn) {
      errno = ENOSYS;
      return -1;
   }

   const char *prefix = getenv("QUASAR_IB_CAPTURE_PREFIX");
   const char *enabled = getenv("QUASAR_IB_CAPTURE_BOS");
   if (prefix && prefix[0] && enabled && enabled[0] && strcmp(enabled, "0")) {
      for (unsigned i = 0; i < MAX_TRACKED_BOS; i++) {
         struct tracked_bo *bo = &bos[i];
         if (!bo->live || bo->cpu != addr || !bo->cpu_size)
            continue;

         const uint64_t bytes = length < bo->cpu_size ? length : bo->cpu_size;
         const unsigned sequence = __sync_fetch_and_add(&unmap_sequence, 1);
         char path[512];
         snprintf(path, sizeof(path), "%s-unmap-%04u-bo-%04u-0x%llx.bin", prefix,
                  sequence, bo->handle, (unsigned long long)bo->gpu_va);
         int out = open(path, O_CREAT | O_TRUNC | O_WRONLY | O_CLOEXEC, 0600);
         uint64_t done = 0;
         if (out >= 0) {
            while (done < bytes) {
               ssize_t written = write(out, bo->cpu + done, bytes - done);
               if (written <= 0)
                  break;
               done += (uint64_t)written;
            }
            close(out);
         }
         trace_event("capture_unmap handle=%u gpu=0x%llx bytes=0x%llx written=0x%llx path=%s\n",
                     bo->handle, (unsigned long long)bo->gpu_va,
                     (unsigned long long)bytes, (unsigned long long)done, path);
         bo->cpu = NULL;
         bo->cpu_size = 0;
      }
   }

   return real_munmap_fn(addr, length);
}
