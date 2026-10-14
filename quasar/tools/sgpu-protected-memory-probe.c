/* Query SGPU protection and queue capabilities without submitting GPU work. */
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <inttypes.h>
#include <sgpu_drm.h>
#include <stdint.h>
#include <stdio.h>
#include <sys/ioctl.h>
#include <unistd.h>

static int query(int fd, uint32_t id, void *data, uint32_t bytes)
{
    struct drm_amdgpu_info info = {
        .query = id, .return_size = bytes, .return_pointer = (uintptr_t)data,
    };
    return ioctl(fd, DRM_IOCTL_AMDGPU_INFO, &info);
}

static void allocation(int fd, const char *label, uint64_t flags)
{
    union drm_amdgpu_gem_create request = {
        .in = {.bo_size = 65536, .alignment = 4096,
               .domains = AMDGPU_GEM_DOMAIN_GTT, .domain_flags = flags},
    };
    errno = 0;
    int result = ioctl(fd, DRM_IOCTL_AMDGPU_GEM_CREATE, &request);
    printf("%s_allocate result=%d errno=%d flags=0x%" PRIx64 "\n",
           label, result, errno, flags);
    if (result == 0) {
        struct drm_gem_close close_bo = {.handle = request.out.handle};
        int close_result = ioctl(fd, DRM_IOCTL_GEM_CLOSE, &close_bo);
        printf("%s_close result=%d\n", label, close_result);
    }
}

int main(void)
{
    setvbuf(stdout, NULL, _IONBF, 0);
    int fd = open("/dev/dri/renderD128", O_RDWR | O_CLOEXEC);
    if (fd < 0) { perror("renderD128"); return 1; }
    struct drm_amdgpu_info_device device = {0};
    if (query(fd, AMDGPU_INFO_DEV_INFO, &device, sizeof(device))) {
        perror("AMDGPU_INFO_DEV_INFO"); close(fd); return 1;
    }
    printf("device_id=0x%x ids_flags=0x%" PRIx64 " kernel_tmz=%u\n",
           device.device_id, (uint64_t)device.ids_flags,
           !!(device.ids_flags & AMDGPU_IDS_FLAGS_TMZ));
    const uint32_t types[] = {AMDGPU_HW_IP_GFX, AMDGPU_HW_IP_COMPUTE};
    const char *names[] = {"gfx", "compute"};
    for (unsigned i = 0; i < 2; i++) {
        struct drm_amdgpu_info_hw_ip ip = {0};
        struct drm_amdgpu_info request = {
            .query = AMDGPU_INFO_HW_IP_INFO, .return_size = sizeof(ip),
            .return_pointer = (uintptr_t)&ip,
            .query_hw_ip = {.type = types[i], .ip_instance = 0},
        };
        int result = ioctl(fd, DRM_IOCTL_AMDGPU_INFO, &request);
        printf("%s_info result=%d available_rings=0x%x ip=%u.%u\n",
               names[i], result, ip.available_rings,
               ip.hw_ip_version_major, ip.hw_ip_version_minor);
    }
    allocation(fd, "plain", AMDGPU_GEM_CREATE_NO_CPU_ACCESS);
    allocation(fd, "encrypted", AMDGPU_GEM_CREATE_NO_CPU_ACCESS | AMDGPU_GEM_CREATE_ENCRYPTED);
    close(fd);
    puts("gpu_commands_submitted=0");
    return 0;
}
