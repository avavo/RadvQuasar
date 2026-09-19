/* Xclipse 940 profile facts, read from the device rather than assumed from
 * the Xclipse 920 reference tree.
 *
 * Every line is either observed or printed as UNKNOWN. Where the 920 tree
 * hardcodes a value, this probe reports what the 940 actually has so the two
 * can be kept apart instead of one being copied onto the other.
 */
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <inttypes.h>
#include <sgpu_drm.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include <sys/ioctl.h>
#include <unistd.h>

static void report_file(const char *label, const char *path)
{
    FILE *f = fopen(path, "r");
    if (!f) { printf("%s=UNREADABLE path=%s errno=%d\n", label, path, errno); return; }
    char buf[256] = {0};
    if (!fgets(buf, sizeof(buf), f)) buf[0] = 0;
    fclose(f);
    buf[strcspn(buf, "\r\n")] = 0;
    printf("%s=%s path=%s\n", label, buf[0] ? buf : "EMPTY", path);
}

int main(void)
{
    setvbuf(stdout, NULL, _IONBF, 0);
    int fd = open("/dev/dri/renderD128", O_RDWR | O_CLOEXEC);
    if (fd < 0) { printf("open_render=FAIL errno=%d\n", errno); return 1; }

    /* DRM driver identity. The 920 tree comments disagree with themselves
     * about whether the fork is DRM 3.40 or 3.42; this settles it for the
     * 940 rather than inheriting either number. */
    char name[64] = {0}, date[64] = {0}, desc[128] = {0};
    struct drm_version v = {0};
    v.name = name; v.name_len = sizeof(name) - 1;
    v.date = date; v.date_len = sizeof(date) - 1;
    v.desc = desc; v.desc_len = sizeof(desc) - 1;
    if (ioctl(fd, DRM_IOCTL_VERSION, &v)) {
        printf("drm_version=UNKNOWN errno=%d\n", errno);
    } else {
        printf("drm_version=%d.%d.%d name=\"%s\" date=\"%s\" desc=\"%s\"\n",
               v.version_major, v.version_minor, v.version_patchlevel, name, date, desc);
    }

    struct drm_amdgpu_info_device dev = {0};
    struct drm_amdgpu_info q = {.query = AMDGPU_INFO_DEV_INFO, .return_size = sizeof(dev),
                                .return_pointer = (uintptr_t)&dev};
    if (ioctl(fd, DRM_IOCTL_AMDGPU_INFO, &q)) {
        printf("dev_info=UNKNOWN errno=%d\n", errno);
    } else {
        printf("device_id=0x%04x chip_rev=0x%08x external_rev=0x%08x family=%u\n",
               dev.device_id, dev.chip_rev, dev.external_rev, dev.family);
        printf("num_cu=%u num_shader_engines=%u num_shader_arrays_per_engine=%u\n",
               dev.cu_active_number, dev.num_shader_engines, dev.num_shader_arrays_per_engine);
        printf("gart_page_size=%u va_min=0x%" PRIx64 " va_max=0x%" PRIx64 " va_align=%u\n",
               dev.gart_page_size, (uint64_t)dev.virtual_address_offset,
               (uint64_t)dev.virtual_address_max, dev.virtual_address_alignment);
        printf("vram_type=%u vram_bit_width=%u ids_flags=0x%" PRIx64 "\n",
               dev.vram_type, dev.vram_bit_width, (uint64_t)dev.ids_flags);
        /* The 920 tree derives its Xclipse model from chip_rev. Print the
         * fields it keys on without claiming which model they select. */
        printf("chip_rev_gen=0x%02x chip_rev_mod=0x%02x (920 tree keys on these)\n",
               (dev.chip_rev >> 24) & 0xff, (dev.chip_rev >> 16) & 0xff);
    }
    close(fd);

    /* The 920 tree hardcodes the platform node address for its memory guard. */
    printf("platform_node_920_reference=16e00000.sgpu\n");
    report_file("memguard_920_path", "/sys/devices/platform/16e00000.sgpu/mem_info_gtt_used");
    report_file("memguard_940_path", "/sys/devices/platform/22200000.sgpu/mem_info_gtt_used");
    report_file("gtt_total_940", "/sys/devices/platform/22200000.sgpu/mem_info_gtt_total");
    puts("sgpu_profile_probe=DONE");
    return 0;
}
