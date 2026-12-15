#define _GNU_SOURCE
#include "sgpu_memory.h"
#include <errno.h>
#include <fcntl.h>
#include <inttypes.h>
#include <limits.h>
#include <linux/dma-heap.h>
#include <sgpu_drm.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <unistd.h>

/* ABI assertions are against the supplied Samsung UAPI, not guessed ioctls. */
_Static_assert(sizeof(union drm_amdgpu_gem_create) == 32, "GEM_CREATE ABI");
_Static_assert(sizeof(union drm_amdgpu_gem_mmap) == 8, "GEM_MMAP ABI");
_Static_assert(sizeof(struct drm_amdgpu_gem_va) == 40, "GEM_VA ABI");
_Static_assert(sizeof(struct drm_amdgpu_info) == 32, "INFO ABI");

static int result(FILE *log, const char *op, int raw, int saved_errno)
{
    int err = raw < 0 ? saved_errno : 0;
    fprintf(log, "op=%s raw=%d errno=%d error=%s\n", op, raw, err,
            err ? strerror(err) : "none");
    fflush(log);
    return err ? -err : 0;
}

static int call_ioctl(FILE *log, int fd, const char *op,
                      unsigned long request, void *arg)
{
    errno = 0;
    int raw = ioctl(fd, request, arg);
    int err = errno;
    fprintf(log, "fd=%d request=0x%lx ", fd, request);
    /* No automatic retries on mutating ioctls. Preserve the exact failure. */
    return result(log, op, raw, err);
}

static int close_logged(FILE *log, int fd, const char *op)
{
    int raw = close(fd);
    int err = errno;
    return result(log, op, raw, err);
}

static void preserve_error(int *status, int cleanup)
{
    if (!*status)
        *status = cleanup;
}

int sgpu_memory_probe(const char *node, bool exercise, const char *heap,
                       bool map_import, FILE *log)
{
    if (!node || !log || (heap && !exercise) || (map_import && !heap))
        return -EINVAL;
    const uint64_t size = 65536; /* Successful capture used a 64 KiB GTT BO. */
    int fd = -1, heap_fd = -1, dma_fd = -1, rc = 0;
    uint32_t handle = 0;
    uint64_t address = 0;
    bool mapped = false;
    void *cpu = MAP_FAILED;
    struct drm_amdgpu_info_device info = {0};
    char name[32] = {0};
    struct drm_version version = {.name = name, .name_len = sizeof(name) - 1};

    fprintf(log, "mode=%s node=%s size=%" PRIu64 " uid=%u\n",
            !exercise ? "query" : heap ? (map_import ? "prime-import-map" : "prime-import") : "native-memory",
            node, size, (unsigned)getuid());
    fd = open(node, O_RDWR | O_CLOEXEC);
    rc = result(log, "open-render", fd, errno);
    if (rc)
        return rc;
    rc = call_ioctl(log, fd, "DRM_VERSION", DRM_IOCTL_VERSION, &version);
    if (rc)
        goto out;
    fprintf(log, "drm_name=%s drm_version=%d.%d.%d\n", name,
            version.version_major, version.version_minor, version.version_patchlevel);
    /* Samsung's platform driver is sgpu, but DRM_VERSION reports amdgpu. */
    if (strcmp(name, "sgpu") && strcmp(name, "amdgpu")) {
        rc = result(log, "require-sgpu", -1, ENODEV);
        goto out;
    }
    struct drm_amdgpu_info query = {
        .return_pointer = (uint64_t)(uintptr_t)&info,
        .return_size = sizeof(info), .query = AMDGPU_INFO_DEV_INFO,
    };
    rc = call_ioctl(log, fd, "DEV_INFO", DRM_IOCTL_AMDGPU_INFO, &query);
    if (rc)
        goto out;
    fprintf(log, "drm_device_id=0x%x chip_rev=0x%x family=%u cu=%u drm_wave=%u "
            "va_start=0x%" PRIx64 " va_max=0x%" PRIx64 " va_align=%u gart_page=%u\n",
            info.device_id, info.chip_rev, info.family, info.cu_active_number,
            info.wave_front_size, (uint64_t)info.virtual_address_offset,
            (uint64_t)info.virtual_address_max, info.virtual_address_alignment,
            info.gart_page_size);
    if (!exercise)
        goto out;
    /* This exercise was measured on Xclipse 940 only; a shared PCI ID is not enough. */
    if (info.device_id != 0x73a0 || info.chip_rev != 0x02600200 || info.family != 147) {
        rc = result(log, "require-captured-device", -1, ENODEV);
        goto out;
    }
    if (heap) {
        fprintf(log, "heap=%s allocation_size=%" PRIu64 "\n", heap, size);
        /* Heap control fd only needs read access; returned DMA-BUF is RW. */
        heap_fd = open(heap, O_RDONLY | O_CLOEXEC);
        rc = result(log, "open-heap", heap_fd, errno);
        if (rc)
            goto out;
        struct dma_heap_allocation_data allocation = {
            .len = size, .fd_flags = O_RDWR | O_CLOEXEC,
        };
        rc = call_ioctl(log, heap_fd, "DMA_HEAP_ALLOC", DMA_HEAP_IOCTL_ALLOC, &allocation);
        if (rc)
            goto out;
        dma_fd = (int)allocation.fd;
        fprintf(log, "dma_buf_fd=%d heap_flags=%" PRIu64 "\n", dma_fd,
                (uint64_t)allocation.heap_flags);
        struct drm_prime_handle prime = {.fd = dma_fd};
        rc = call_ioctl(log, fd, "PRIME_FD_TO_HANDLE", DRM_IOCTL_PRIME_FD_TO_HANDLE, &prime);
        if (!rc) {
            handle = prime.handle;
            fprintf(log, "import_handle=%u (import only; no GPU access tested)\n", handle);
        }
        if (rc || !map_import)
            goto out;
    }

    uint64_t alignment = info.virtual_address_alignment;
    if (!alignment || !info.gart_page_size) {
        rc = result(log, "query-memory-alignment", -1, EINVAL);
        goto out;
    }
    if (alignment < info.gart_page_size)
        alignment = info.gart_page_size;
    long cpu_page = sysconf(_SC_PAGESIZE);
    if (cpu_page <= 0) {
        rc = result(log, "cpu-page-size", -1, EINVAL);
        goto out;
    }
    if (alignment < (uint64_t)cpu_page)
        alignment = (uint64_t)cpu_page;
    rc = sgpu_memory_layout(info.virtual_address_offset, info.virtual_address_max,
                            alignment, size, &address);
    if (rc) {
        result(log, "validate-va-range", -1, -rc);
        goto out;
    }
    if (heap)
        goto map_bo;
    union drm_amdgpu_gem_create create = {.in = {
        .bo_size = size, .alignment = alignment,
        .domains = AMDGPU_GEM_DOMAIN_GTT,
        .domain_flags = AMDGPU_GEM_CREATE_CPU_ACCESS_REQUIRED,
    }};
    fprintf(log, "domain=GTT allocation_alignment=%" PRIu64 " va=0x%" PRIx64 "\n",
            alignment, address);
    rc = call_ioctl(log, fd, "GEM_CREATE", DRM_IOCTL_AMDGPU_GEM_CREATE, &create);
    if (rc)
        goto out;
    handle = create.out.handle;
    fprintf(log, "native_handle=%u\n", handle);
    union drm_amdgpu_gem_mmap mmap_args = {.in = {.handle = handle}};
    rc = call_ioctl(log, fd, "GEM_MMAP", DRM_IOCTL_AMDGPU_GEM_MMAP, &mmap_args);
    if (rc)
        goto out;
    if (mmap_args.out.addr_ptr > INT64_MAX) {
        rc = result(log, "mmap-offset-overflow", -1, EOVERFLOW);
        goto out;
    }
    cpu = mmap(NULL, (size_t)size, PROT_READ | PROT_WRITE, MAP_SHARED,
               fd, (off_t)mmap_args.out.addr_ptr);
    rc = result(log, "mmap", cpu == MAP_FAILED ? -1 : 0, errno);
    if (rc)
        goto out;
    volatile unsigned char *bytes = cpu;
    for (size_t i = 0; i < size; ++i)
        bytes[i] = (unsigned char)(i ^ 0xab);
    for (size_t i = 0; i < size; ++i) {
        if (bytes[i] != (unsigned char)(i ^ 0xab)) {
            fprintf(log, "mismatch_offset=%zu\n", i);
            rc = result(log, "cpu-readback", -1, EIO);
            goto out;
        }
    }
    result(log, "cpu-readback-only", 0, 0);
map_bo: ;
    struct drm_amdgpu_gem_va va = {
        .handle = handle, .operation = AMDGPU_VA_OP_MAP,
        .flags = AMDGPU_VM_PAGE_READABLE | AMDGPU_VM_PAGE_WRITEABLE,
        .va_address = address, .map_size = size,
    };
    rc = call_ioctl(log, fd, "VA_MAP", DRM_IOCTL_AMDGPU_GEM_VA, &va);
    if (rc)
        goto out;
    mapped = true;

out:
    if (mapped) {
        struct drm_amdgpu_gem_va unmap = {
            .handle = handle, .operation = AMDGPU_VA_OP_UNMAP,
            .va_address = address, .map_size = size,
        };
        preserve_error(&rc, call_ioctl(log, fd, "VA_UNMAP", DRM_IOCTL_AMDGPU_GEM_VA, &unmap));
    }
    if (cpu != MAP_FAILED) {
        int raw = munmap(cpu, (size_t)size);
        preserve_error(&rc, result(log, "munmap", raw, errno));
    }
    if (handle) {
        struct drm_gem_close close_bo = {.handle = handle};
        preserve_error(&rc, call_ioctl(log, fd, "GEM_CLOSE", DRM_IOCTL_GEM_CLOSE, &close_bo));
    }
    if (dma_fd >= 0)
        preserve_error(&rc, close_logged(log, dma_fd, "close-dma-buf"));
    if (heap_fd >= 0)
        preserve_error(&rc, close_logged(log, heap_fd, "close-heap"));
    preserve_error(&rc, close_logged(log, fd, "close-render"));
    fprintf(log, "result=%s status=%d gpu_submission=not-tested gpu_cache=not-tested\n",
            rc ? "FAIL" : "PASS", rc);
    return rc;
}
