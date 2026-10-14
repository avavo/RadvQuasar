/* Log SGPU allocation and context parameters without modifying ioctls. */
#define _GNU_SOURCE
#include <dlfcn.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <sys/ioctl.h>
#include <unistd.h>
#include "sgpu_drm.h"

int ioctl(int fd, int request, ...)
{
    va_list args;
    va_start(args, request);
    void *arg = va_arg(args, void *);
    va_end(args);
    static int (*real_ioctl)(int, int, ...);
    if (!real_ioctl) real_ioctl = dlsym(RTLD_NEXT, "ioctl");
    if ((unsigned)request == DRM_IOCTL_AMDGPU_GEM_CREATE && arg) {
        union drm_amdgpu_gem_create *create = arg;
        fprintf(stderr, "TRACE GEM_CREATE size=%llu align=%llu domain=0x%llx flags=0x%llx\n",
                (unsigned long long)create->in.bo_size, (unsigned long long)create->in.alignment,
                (unsigned long long)create->in.domains, (unsigned long long)create->in.domain_flags);
    }
    if ((unsigned)request == DRM_IOCTL_AMDGPU_CTX && arg) {
        union drm_amdgpu_ctx *ctx = arg;
        fprintf(stderr, "TRACE CTX op=%u flags=0x%x priority=%d id=%u\n",
                ctx->in.op, ctx->in.flags, ctx->in.priority, ctx->in.ctx_id);
    }
    if ((unsigned)request == DRM_IOCTL_AMDGPU_CS && arg) {
        union drm_amdgpu_cs *cs = arg;
        const uint64_t *chunks = (const void *)(uintptr_t)cs->in.chunks;
        for (unsigned i = 0; i < cs->in.num_chunks; i++) {
            const struct drm_amdgpu_cs_chunk *chunk = (const void *)(uintptr_t)chunks[i];
            if (chunk->chunk_id == AMDGPU_CHUNK_ID_IB) {
                const struct drm_amdgpu_cs_chunk_ib *ib = (const void *)(uintptr_t)chunk->chunk_data;
                fprintf(stderr, "TRACE IB ip=%u ring=%u flags=0x%x size=%u\n",
                        ib->ip_type, ib->ring, ib->flags, ib->ib_bytes);
            }
        }
    }
    if ((unsigned)request == DRM_IOCTL_SGPU_GEM_CREATE && arg) {
        struct drm_sgpu_gem_create *create = arg;
        fprintf(stderr, "TRACE SGPU_GEM_CREATE size=%llu align=%llu domain=0x%llx flags=0x%llx\n",
                (unsigned long long)create->gem_create_info.in.bo_size,
                (unsigned long long)create->gem_create_info.in.alignment,
                (unsigned long long)create->gem_create_info.in.domains,
                (unsigned long long)create->gem_create_info.in.domain_flags);
    }
    if ((unsigned)request == DRM_IOCTL_PRIME_FD_TO_HANDLE && arg) {
        struct drm_prime_handle *prime = arg;
        fprintf(stderr, "TRACE PRIME_IMPORT fd=%d flags=0x%x\n", prime->fd, prime->flags);
    }
    if (_IOC_TYPE((unsigned)request) == 'H' || _IOC_TYPE((unsigned)request) == 'I') {
        char path[64], target[256];
        snprintf(path, sizeof(path), "/proc/self/fd/%d", fd);
        ssize_t length = readlink(path, target, sizeof(target) - 1);
        if (length >= 0) target[length] = 0; else target[0] = 0;
        fprintf(stderr, "TRACE DMA_ALLOCATOR fd=%d path=%s request=0x%x\n", fd, target, (unsigned)request);
        if (_IOC_TYPE((unsigned)request) == 'H' && _IOC_SIZE((unsigned)request) == 24 && arg) {
            const uint64_t *data = arg;
            fprintf(stderr, "TRACE DMA_HEAP len=%llu fd_flags=0x%x heap_flags=0x%llx\n",
                    (unsigned long long)data[0], ((const uint32_t *)arg)[3], (unsigned long long)data[2]);
        }
    }
    return real_ioctl(fd, request, arg);
}
