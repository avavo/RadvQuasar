#define _GNU_SOURCE
#include "sgpu_import_abi.h"
#include <dlfcn.h>
#include <errno.h>
#include <fcntl.h>
#include <inttypes.h>
#include <linux/dma-heap.h>
#include <sgpu_drm.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <unistd.h>

static int log_return(const char *op, int raw, int saved_errno)
{
    /* Library returns can be -errno OR -1. Keep both, don't guess the cause. */
    printf("op=%s raw=%d saved_errno=%d errno_text=%s\n", op, raw,
           saved_errno, saved_errno ? strerror(saved_errno) : "none");
    fflush(stdout);
    return raw;
}

static void log_cleanup(const char *op, int raw, int err, int *failed)
{
    log_return(op, raw, err);
    if (raw)
        *failed = 1;
}

int main(int argc, char **argv)
{
    const char *heap = "/dev/dma_heap/system-uncached";
    const char *library = "/vendor/lib64/libdrm_sgpu.so";
    uint64_t size = 65536;
    for (int i = 1; i < argc; ++i) {
        if (!strcmp(argv[i], "--heap") && i + 1 < argc)
            heap = argv[++i];
        else if (!strcmp(argv[i], "--library") && i + 1 < argc)
            library = argv[++i];
        else if (!strcmp(argv[i], "--size") && i + 1 < argc &&
                 (!strcmp(argv[i + 1], "4096") || !strcmp(argv[i + 1], "65536")))
            size = (uint64_t)strtoull(argv[++i], NULL, 10);
        else {
            fprintf(stderr, "Usage: %s [--heap PATH] [--library PATH] [--size 4096|65536]\n"
                    "Default 64 KiB; no VA mapping or GPU submission.\n", argv[0]);
            return !strcmp(argv[i], "--help") ? EXIT_SUCCESS : EXIT_FAILURE;
        }
    }
    int failed = 1, fd = -1, heap_fd = -1, dma_fd = -1;
    void *lib = NULL, *device = NULL;
    struct sgpu_import_result imported = {0};
    struct sgpu_import_api api = {0};
    printf("library=%s heap=%s handle_type=%d allocation_size=%" PRIu64 "\n",
           library, heap, SGPU_IMPORT_DMA_BUF_FD, size);
    lib = dlopen(library, RTLD_NOW | RTLD_LOCAL);
    if (!lib) {
        fprintf(stderr, "op=dlopen error=%s\n", dlerror());
        goto out;
    }
#define LOAD(member, name) do { \
    dlerror(); \
    void *symbol = dlsym(lib, name); \
    const char *error = dlerror(); \
    if (error || !symbol) { \
        fprintf(stderr, "symbol=%s error=%s\n", name, error ? error : "NULL"); \
        goto out; \
    } \
    _Static_assert(sizeof(api.member) == sizeof(symbol), "Function pointer ABI"); \
    memcpy(&api.member, &symbol, sizeof(symbol)); \
} while (0)
    LOAD(initialize, "amdgpu_device_initialize");
    LOAD(deinitialize, "amdgpu_device_deinitialize");
    LOAD(import_bo, "amdgpu_bo_import");
    LOAD(free_bo, "amdgpu_bo_free");
#undef LOAD
    fd = open("/dev/dri/renderD128", O_RDWR | O_CLOEXEC);
    log_return("open-render", fd, fd < 0 ? errno : 0);
    if (fd < 0)
        goto out;
    char name[32] = {0};
    struct drm_version version = {.name = name, .name_len = sizeof(name) - 1};
    errno = 0;
    int rc = ioctl(fd, DRM_IOCTL_VERSION, &version);
    if (log_return("DRM_VERSION", rc, errno) ||
        (strcmp(name, "sgpu") && strcmp(name, "amdgpu"))) {
        fprintf(stderr, "Expected sgpu/amdgpu; queried name=%s\n", name);
        goto out;
    }
    struct drm_amdgpu_info_device info = {0};
    struct drm_amdgpu_info query = {
        .return_pointer = (uint64_t)(uintptr_t)&info, .return_size = sizeof(info),
        .query = AMDGPU_INFO_DEV_INFO,
    };
    errno = 0;
    rc = ioctl(fd, DRM_IOCTL_AMDGPU_INFO, &query);
    if (log_return("DEV_INFO", rc, errno) || info.device_id != 0x73a0 || info.family != 147) {
        fprintf(stderr, "Expected captured SGPU: device=0x%x family=%u\n", info.device_id, info.family);
        goto out;
    }
    uint32_t major = 0, minor = 0;
    errno = 0;
    rc = api.initialize(fd, &major, &minor, &device);
    if (log_return("amdgpu_device_initialize", rc, errno) || !device) {
        device = NULL; /* Failure does not transfer device ownership. */
        goto out;
    }
    printf("libdrm_version=%u.%u\n", major, minor);
    heap_fd = open(heap, O_RDONLY | O_CLOEXEC);
    log_return("open-heap", heap_fd, heap_fd < 0 ? errno : 0);
    if (heap_fd < 0)
        goto out;
    struct dma_heap_allocation_data allocation = {
        .len = size, .fd_flags = O_RDWR | O_CLOEXEC,
    };
    printf("request=0x%lx fd=%d\n", (unsigned long)DMA_HEAP_IOCTL_ALLOC, heap_fd);
    errno = 0;
    rc = ioctl(heap_fd, DMA_HEAP_IOCTL_ALLOC, &allocation);
    if (log_return("DMA_HEAP_ALLOC", rc, errno))
        goto out;
    dma_fd = (int)allocation.fd;
    printf("dma_buf_fd=%d import_result_capacity=%zu\n", dma_fd, sizeof(imported));
    errno = 0;
    rc = api.import_bo(device, SGPU_IMPORT_DMA_BUF_FD, (uint32_t)dma_fd, &imported);
    if (log_return("amdgpu_bo_import", rc, errno)) {
        /* Outputs are only owned by the caller after successful import. */
        imported.buf_handle = NULL;
        goto out;
    }
    if (!imported.buf_handle || imported.alloc_size < allocation.len) {
        fprintf(stderr, "Invalid import result: handle=%p size=%" PRIu64 "\n",
                imported.buf_handle, imported.alloc_size);
        goto out;
    }
    printf("import_handle=%p alloc_size=%" PRIu64 "\n", imported.buf_handle, imported.alloc_size);
    failed = 0;
out:
    if (imported.buf_handle) {
        errno = 0;
        int raw = api.free_bo(imported.buf_handle);
        log_cleanup("amdgpu_bo_free", raw, errno, &failed);
    }
    if (dma_fd >= 0) {
        errno = 0;
        int raw = close(dma_fd);
        log_cleanup("close-dma-buf", raw, errno, &failed);
    }
    if (heap_fd >= 0) {
        errno = 0;
        int raw = close(heap_fd);
        log_cleanup("close-heap", raw, errno, &failed);
    }
    if (device) {
        errno = 0;
        int raw = api.deinitialize(device);
        log_cleanup("amdgpu_device_deinitialize", raw, errno, &failed);
    }
    if (fd >= 0) {
        errno = 0;
        int raw = close(fd);
        log_cleanup("close-render", raw, errno, &failed);
    }
    if (lib && dlclose(lib)) {
        fprintf(stderr, "op=dlclose error=%s\n", dlerror());
        failed = 1;
    }
    printf("result=%s gpu_submission=not-tested\n", failed ? "FAIL" : "PASS");
    return failed ? EXIT_FAILURE : EXIT_SUCCESS;
}
