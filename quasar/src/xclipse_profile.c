#include "xclipse_profile.h"
#include "quasar_device_contract.h"

#include <stddef.h>
#include <stdlib.h>

#ifdef __ANDROID__
#include <sys/system_properties.h>
#endif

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

static const struct xclipse_profile xclipse540 = {
    .generation = XCLIPSE_GENERATION_540,
    .name = "Samsung Xclipse 540 / ARIEL",
    .vendor_id = 0x144d,
    .device_id = 0x02300100,
    .drm_device_id = 0x73a0,
    .drm_family = 147,
    .drm_wavefront_size = 32,
    .active_cu_count = 4,
    .shader_engine_count = 1,
    .shader_arrays_per_engine = 1,
    .simd_per_cu = 2,
    .wavefront_size = 64,
    .render_node = "/dev/dri/renderD128",
};

/* Jim's revision table identifies these chips. Topology remains unknown until
 * queried on hardware. */
static const struct xclipse_profile xclipse920 = {
    .generation = XCLIPSE_GENERATION_920, .name = "Samsung Xclipse 920 / VOYAGER",
    .vendor_id = 0x144d, .device_id = 0x00600201, .drm_device_id = 0x73a0,
    .drm_family = 144, .render_node = "/dev/dri/renderD128",
};
static const struct xclipse_profile xclipse530 = {
    .generation = XCLIPSE_GENERATION_530, .name = "Samsung Xclipse 530 / TITAN",
    .vendor_id = 0x144d, .device_id = 0x01300100, .drm_device_id = 0x73a0,
    .drm_family = 147, .render_node = "/dev/dri/renderD128",
};

const struct xclipse_profile *xclipse_profile_xclipse920(void) { return &xclipse920; }
const struct xclipse_profile *xclipse_profile_xclipse530(void) { return &xclipse530; }

const struct xclipse_profile *
xclipse_profile_xclipse940(void)
{
    return &xclipse940;
}

const struct xclipse_profile *
xclipse_profile_xclipse540(void)
{
    return &xclipse540;
}

const struct xclipse_profile *
xclipse_profile_for_soc(const char *soc_model)
{
    switch (quasar_soc_identify(0x73a0, 0, soc_model)) {
    case QUASAR_SOC_940:
        return &xclipse940;
    case QUASAR_SOC_540:
        return &xclipse540;
    case QUASAR_SOC_920:
        return &xclipse920;
    case QUASAR_SOC_530:
        return &xclipse530;
    default:
        return NULL;
    }
}

const struct xclipse_profile *
xclipse_profile_for_current_device(void)
{
#ifdef __ANDROID__
    char soc_model[92] = {0};
    if (__system_property_get("ro.soc.model", soc_model) > 0)
        return xclipse_profile_for_soc(soc_model);
    return NULL;
#else
    const char *override = getenv("QUASAR_SOC_MODEL");
    if (override && override[0])
        return xclipse_profile_for_soc(override);
    return NULL;
#endif
}

const struct xclipse_profile *
xclipse_profile_default_for_ids(uint32_t vendor_id, uint32_t device_id)
{
    if (vendor_id == xclipse940.vendor_id && device_id == xclipse940.device_id)
        return &xclipse940;
    if (vendor_id == xclipse540.vendor_id && device_id == xclipse540.device_id)
        return &xclipse540;
    if (vendor_id == xclipse920.vendor_id && device_id == xclipse920.device_id)
        return &xclipse920;
    if (vendor_id == xclipse530.vendor_id && device_id == xclipse530.device_id)
        return &xclipse530;

    return NULL;
}

bool xclipse_profile_is_supported(const struct xclipse_profile *profile)
{
    if (!profile)
        return false;

    return profile == &xclipse940 || profile == &xclipse540 ||
           profile == &xclipse920 || profile == &xclipse530;
}

const struct xclipse_profile *
xclipse_profile_for_drm(uint32_t family, uint32_t device_id)
{
    /* Legacy query without a chip revision is only unambiguous for the original 940 caller. */
    if (family == xclipse940.drm_family && device_id == xclipse940.drm_device_id)
        return &xclipse940;
    return NULL;
}

const struct xclipse_profile *
xclipse_profile_for_drm_revision(uint32_t family, uint32_t device_id, uint32_t chip_revision)
{
    if (family != xclipse940.drm_family && family != xclipse920.drm_family)
        return NULL;

    enum quasar_soc model = quasar_soc_identify(device_id, chip_revision, NULL);
    if ((model == QUASAR_SOC_920 && family != xclipse920.drm_family) ||
        (model != QUASAR_SOC_920 && family != xclipse940.drm_family))
        return NULL;
    switch (model) {
    case QUASAR_SOC_940:
        return &xclipse940;
    case QUASAR_SOC_540:
        return &xclipse540;
    case QUASAR_SOC_920:
        return &xclipse920;
    case QUASAR_SOC_530:
        return &xclipse530;
    default:
        return NULL;
    }
}
