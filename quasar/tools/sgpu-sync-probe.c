#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <inttypes.h>
#include <sgpu_drm.h>
#include <stdio.h>
#include <string.h>
#include <sys/ioctl.h>
#include <unistd.h>

/* Context lifecycle and CPU-signalled fences only. NO command submission. */
static int call(int fd, const char *op, unsigned long request, void *arg)
{
    errno = 0;
    int raw = ioctl(fd, request, arg), error = errno;
    printf("op=%s fd=%d request=0x%lx raw=%d errno=%d\n", op, fd, request, raw, error);
    fflush(stdout);
    return raw < 0 ? -error : 0;
}

static void preserve(int *rc, int cleanup)
{
    if (!*rc)
        *rc = cleanup;
}

int main(void)
{
    int rc = 0, sync_fd = -1;
    uint32_t context = 0, handles[2] = {0};
    int fd = open("/dev/dri/renderD128", O_RDWR | O_CLOEXEC);
    if (fd < 0) {
        perror("open-render");
        return 1;
    }
    struct drm_amdgpu_info_device info = {0};
    struct drm_amdgpu_info query = {
        .return_pointer = (uint64_t)(uintptr_t)&info, .return_size = sizeof(info),
        .query = AMDGPU_INFO_DEV_INFO,
    };
    rc = call(fd, "DEV_INFO", DRM_IOCTL_AMDGPU_INFO, &query);
    if (rc)
        goto out;
    if (info.device_id != 0x73a0 || info.family != 147) {
        rc = -ENODEV;
        goto out;
    }
    for (uint32_t engine = AMDGPU_HW_IP_GFX; engine <= AMDGPU_HW_IP_DMA; ++engine) {
        struct drm_amdgpu_info_hw_ip ip = {0};
        query = (struct drm_amdgpu_info){
            .return_pointer = (uint64_t)(uintptr_t)&ip, .return_size = sizeof(ip),
            .query = AMDGPU_INFO_HW_IP_INFO, .query_hw_ip = {.type = engine},
        };
        rc = call(fd, "HW_IP_INFO", DRM_IOCTL_AMDGPU_INFO, &query);
        if (rc)
            goto out;
        printf("engine=%u version=%u.%u rings=0x%x ib_alignment=%u/%u\n", engine,
               ip.hw_ip_version_major, ip.hw_ip_version_minor, ip.available_rings,
               ip.ib_start_alignment, ip.ib_size_alignment);
    }
    union drm_amdgpu_ctx ctx = {.in = {
        .op = AMDGPU_CTX_OP_ALLOC_CTX, .priority = AMDGPU_CTX_PRIORITY_NORMAL,
    }};
    rc = call(fd, "CTX_ALLOC", DRM_IOCTL_AMDGPU_CTX, &ctx);
    if (rc)
        goto out;
    context = ctx.out.alloc.ctx_id;
    ctx = (union drm_amdgpu_ctx){.in = {.op = AMDGPU_CTX_OP_QUERY_STATE, .ctx_id = context}};
    rc = call(fd, "CTX_QUERY_STATE", DRM_IOCTL_AMDGPU_CTX, &ctx);
    if (rc)
        goto out;
    printf("context=%u hangs=%u reset_status=%u\n", context, ctx.out.state.hangs,
           ctx.out.state.reset_status);
    if (ctx.out.state.hangs || ctx.out.state.reset_status) {
        rc = -EIO;
        goto out;
    }
    for (unsigned i = 0; i < 2; ++i) {
        struct drm_syncobj_create create = {0};
        rc = call(fd, "SYNCOBJ_CREATE", DRM_IOCTL_SYNCOBJ_CREATE, &create);
        if (rc)
            goto out;
        handles[i] = create.handle;
    }
    struct drm_syncobj_array signal = {
        .handles = (uint64_t)(uintptr_t)&handles[0], .count_handles = 1,
    };
    rc = call(fd, "CPU_SIGNAL", DRM_IOCTL_SYNCOBJ_SIGNAL, &signal);
    if (rc)
        goto out;
    struct drm_syncobj_wait wait = {
        .handles = (uint64_t)(uintptr_t)&handles[0], .count_handles = 1,
        .timeout_nsec = 0, .flags = DRM_SYNCOBJ_WAIT_FLAGS_WAIT_ALL,
    };
    rc = call(fd, "WAIT_CPU_SIGNALED", DRM_IOCTL_SYNCOBJ_WAIT, &wait);
    if (rc)
        goto out;
    struct drm_syncobj_handle export = {
        .handle = handles[0], .flags = DRM_SYNCOBJ_HANDLE_TO_FD_FLAGS_EXPORT_SYNC_FILE,
        .fd = -1,
    };
    rc = call(fd, "EXPORT_SYNC_FILE", DRM_IOCTL_SYNCOBJ_HANDLE_TO_FD, &export);
    if (rc)
        goto out;
    sync_fd = export.fd;
    struct drm_syncobj_handle import = {
        .handle = handles[1], .flags = DRM_SYNCOBJ_FD_TO_HANDLE_FLAGS_IMPORT_SYNC_FILE,
        .fd = sync_fd,
    };
    rc = call(fd, "IMPORT_SYNC_FILE", DRM_IOCTL_SYNCOBJ_FD_TO_HANDLE, &import);
    if (rc)
        goto out;
    wait.handles = (uint64_t)(uintptr_t)&handles[1];
    rc = call(fd, "WAIT_IMPORTED_SYNC_FILE", DRM_IOCTL_SYNCOBJ_WAIT, &wait);
    if (rc)
        goto out;
    rc = call(fd, "SYNCOBJ_RESET", DRM_IOCTL_SYNCOBJ_RESET, &signal);
    if (rc)
        goto out;
    wait.handles = (uint64_t)(uintptr_t)&handles[0];
    wait.flags |= DRM_SYNCOBJ_WAIT_FLAGS_WAIT_FOR_SUBMIT;
    rc = call(fd, "WAIT_RESET_EXPECT_ETIME", DRM_IOCTL_SYNCOBJ_WAIT, &wait);
    if (rc != -ETIME) {
        if (!rc)
            rc = -EIO;
        goto out;
    }
    rc = 0;
    puts("expected_timeout=PASS (CPU reset syncobj, not GPU timeout)");
out:
    if (sync_fd >= 0) {
        int raw = close(sync_fd);
        preserve(&rc, raw ? -errno : 0);
        printf("close_sync_file=%d\n", raw);
    }
    for (unsigned i = 0; i < 2; ++i) {
        if (handles[i]) {
            struct drm_syncobj_destroy destroy = {.handle = handles[i]};
            preserve(&rc, call(fd, "SYNCOBJ_DESTROY", DRM_IOCTL_SYNCOBJ_DESTROY, &destroy));
        }
    }
    if (context) {
        union drm_amdgpu_ctx free_ctx = {.in = {.op = AMDGPU_CTX_OP_FREE_CTX, .ctx_id = context}};
        preserve(&rc, call(fd, "CTX_FREE", DRM_IOCTL_AMDGPU_CTX, &free_ctx));
    }
    int raw = close(fd);
    preserve(&rc, raw ? -errno : 0);
    printf("close_render=%d\nresult=%s status=%d gpu_submission=not-tested gpu_fence=not-tested\n",
           raw, rc ? "FAIL" : "PASS", rc);
    return rc ? 1 : 0;
}
