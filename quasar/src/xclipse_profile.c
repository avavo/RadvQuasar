#include "xclipse_profile.h"

#include <stddef.h>

static const struct xclipse_profile xclipse940 = {
    .generation = XCLIPSE_GENERATION_940,
    .name = "Samsung Xclipse 940",
    .vendor_id = 0x144d,
    .device_id = 0x02600200,
    .drm_device_id = 0x73a0,
    .drm_family = 147,
    .drm_wavefront_size = 32,
    .active_cu_count = 12,
    .shader_engine_count = 1,
    .shader_arrays_per_engine = 2,
    .simd_per_cu = 2,
    .wavefront_size = 64,
    .render_node = "/dev/dri/renderD128",
};

const struct xclipse_profile *
xclipse_profile_xclipse940(void)
{
    return &xclipse940;
}

const struct xclipse_profile *
xclipse_profile_default_for_ids(uint32_t vendor_id, uint32_t device_id)
{
    if (vendor_id == xclipse940.vendor_id && device_id == xclipse940.device_id)
        return &xclipse940;

    return NULL;
}

bool xclipse_profile_is_supported(const struct xclipse_profile *profile)
{
    if (!profile)
        return false;

    return profile->generation != XCLIPSE_GENERATION_UNKNOWN &&
           profile->active_cu_count != 0 &&
           profile->wavefront_size != 0;
}

const struct xclipse_profile *
xclipse_profile_for_drm(uint32_t family, uint32_t device_id)
{
    if (family == xclipse940.drm_family && device_id == xclipse940.drm_device_id)
        return &xclipse940;
    return NULL;
}
