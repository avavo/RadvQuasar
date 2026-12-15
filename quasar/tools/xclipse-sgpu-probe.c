#include <stdio.h>
#include <stdlib.h>

#include "sgpu_backend.h"

static void print_status(const char *label, int value)
{
    printf("%-28s %s\n", label, value ? "yes" : "no");
}

int main(void)
{
    const struct xclipse_profile *profile = xclipse_profile_for_current_device();
    struct sgpu_backend *backend = NULL;
    struct sgpu_device_info info;

    printf("Quasar Xclipse SGPU probe\n\n");
    if (!xclipse_profile_is_supported(profile)) {
        fprintf(stderr, "no supported Xclipse profile for this device; set QUASAR_SOC_MODEL on non-Android hosts\n");
        return EXIT_FAILURE;
    }
    printf("profile                      %s\n", profile->name);
    printf("vendor                       0x%04x\n", profile->vendor_id);
    printf("device                       0x%08x\n", profile->device_id);
    printf("active CUs                   %u\n", profile->active_cu_count);
    printf("shader engines               %u\n", profile->shader_engine_count);
    printf("shader arrays / engine       %u\n", profile->shader_arrays_per_engine);
    printf("SIMDs / CU                   %u\n", profile->simd_per_cu);
    printf("stock Vulkan wavefront       %u\n", profile->wavefront_size);
    printf("captured DRM device          0x%x (family %u)\n",
           profile->drm_device_id, profile->drm_family);
    printf("captured DRM wavefront       %u\n", profile->drm_wavefront_size);
    printf("Values above are static captures, not live GPU queries.\n");
    printf("render node                  %s\n\n", profile->render_node);

    int rc = sgpu_backend_open(&backend, profile->render_node);
    if (rc != 0) {
        fprintf(stderr, "cannot open %s: %d\n", profile->render_node, rc);
        return EXIT_FAILURE;
    }

    rc = sgpu_backend_probe(backend, &info);
    if (rc != 0) {
        fprintf(stderr, "probe failed: %d\n", rc);
        sgpu_backend_close(backend);
        return EXIT_FAILURE;
    }

    print_status("libdrm_sgpu loaded", info.libdrm_loaded);
    if (info.libdrm_error[0])
        printf("loader diagnostics           %s\n", info.libdrm_error);
    print_status("AMDGPU symbol surface", info.has_amdgpu_surface);
    print_status("SGPU symbol surface", info.has_sgpu_surface);

    printf("\nNo command submission is performed by this probe.\n");

    sgpu_backend_close(backend);
    return EXIT_SUCCESS;
}
