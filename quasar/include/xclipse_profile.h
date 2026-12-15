#ifndef XCLIPSE_PROFILE_H
#define XCLIPSE_PROFILE_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

enum xclipse_generation {
    XCLIPSE_GENERATION_UNKNOWN = 0,
    XCLIPSE_GENERATION_920,
    XCLIPSE_GENERATION_930,
    XCLIPSE_GENERATION_940,
    XCLIPSE_GENERATION_950,
    XCLIPSE_GENERATION_540,
    XCLIPSE_GENERATION_530,
};

struct xclipse_profile {
    enum xclipse_generation generation;
    const char *name;
    uint32_t vendor_id;
    uint32_t device_id;
    /* IDs and wave size from the DRM query, distinct from stock Vulkan. */
    uint32_t drm_device_id;
    uint32_t drm_family;
    uint32_t drm_wavefront_size;
    uint32_t active_cu_count;
    uint32_t shader_engine_count;
    uint32_t shader_arrays_per_engine;
    uint32_t simd_per_cu;
    uint32_t wavefront_size;
    const char *render_node;
};

const struct xclipse_profile *xclipse_profile_xclipse940(void);
const struct xclipse_profile *xclipse_profile_xclipse540(void);
const struct xclipse_profile *xclipse_profile_xclipse920(void);
const struct xclipse_profile *xclipse_profile_xclipse530(void);
const struct xclipse_profile *xclipse_profile_for_soc(const char *soc_model);
const struct xclipse_profile *xclipse_profile_for_current_device(void);
const struct xclipse_profile *xclipse_profile_default_for_ids(uint32_t vendor_id,
                                                                uint32_t device_id);
bool xclipse_profile_is_supported(const struct xclipse_profile *profile);
const struct xclipse_profile *xclipse_profile_for_drm(uint32_t family,
                                                      uint32_t device_id);
const struct xclipse_profile *xclipse_profile_for_drm_revision(uint32_t family,
                                                               uint32_t device_id,
                                                               uint32_t chip_revision);

#ifdef __cplusplus
}
#endif

#endif
