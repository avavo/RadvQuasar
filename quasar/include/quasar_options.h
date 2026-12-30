/* SPDX-License-Identifier: MIT */
#ifndef QUASAR_OPTIONS_H
#define QUASAR_OPTIONS_H
#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>
#ifdef __cplusplus
extern "C" {
#endif
bool quasar_parse_u32(const char *text, int base, uint32_t *value);
size_t quasar_read_property(const char *name, char *value, size_t capacity);
uint32_t quasar_cached_u32(const char *environment, int base, uint32_t fallback);
bool quasar_parse_integer(const char *text, int base, int *value);
int quasar_option_integer(const char *environment, const char *property, int base,
                          int fallback, const char **source);
int quasar_cached_integer(const char *environment, const char *property, int base,
                           int fallback);
/* Keep RADV as the owner of its native disk cache. */
static inline bool
quasar_artifact_cache_native_disk_enabled(void)
{
   return quasar_cached_integer("QUASAR_ARTIFACT_CACHE_DISK", "debug.quasar_artifact_cache_disk", 10, 1) != 0;
}

/* One texture and memory preset per driver process. */
static inline bool
quasar_ram_enabled(void)
{
   return quasar_cached_integer("QUASAR_RAM", NULL, 10, 0) == 1;
}

/* Xclipse 940 shares system RAM with Android. Enable both live
 * VK_EXT_memory_budget reporting and the existing large-BO admission guard.
 * The budget is advisory, while the guard can reject new allocations beyond
 * the memory/GTT caps. Neither policy reclaims already allocated BOs.
 * Set QUASAR_MEMORY_LIMITS=0 to disable both policies.
 */
static inline bool
quasar_memory_limits_enabled(void)
{
   return quasar_cached_integer("QUASAR_MEMORY_LIMITS", "debug.quasar_memory_limits", 10, 1) == 1;
}

enum quasar_bcn_memory_profile {
   QUASAR_BCN_PROFILE_FIDELITY = 4,
   QUASAR_BCN_PROFILE_ASTC_12 = 12,
};

/* The driver policy is the default. ASTC 12x12 is an explicit BC7 memory
 * option; eligible 3D images fall back to ASTC 8x8. */
static inline unsigned
quasar_bcn_memory_profile(void)
{
   if (quasar_cached_integer("QUASAR_ASTC_12", NULL, 10, 0) == 1)
      return QUASAR_BCN_PROFILE_ASTC_12;
   return QUASAR_BCN_PROFILE_FIDELITY;
}

static inline bool
quasar_bcn_memory_profile_explicit(void)
{
   return quasar_cached_integer("QUASAR_ASTC_12", NULL, 10, 0) == 1;
}

static inline bool
quasar_soft_fp64_enabled(void)
{
   return quasar_cached_integer("RADV_XCLIPSE_SOFT_FP64", "debug.radv_xclipse_soft_fp64", 10, 1) != 0;
}

static inline bool
quasar_device_load_dlc_enabled(void)
{
   return quasar_cached_integer("RADV_XCLIPSE_DLC", "debug.radv_xclipse_dlc", 10, 1) != 0;
}

enum quasar_texture_feature {
   QUASAR_TEXTURE_MIN_LOD = 1 << 0,
   QUASAR_TEXTURE_MINMAX = 1 << 1,
   QUASAR_TEXTURE_FILTER_3D = 1 << 2,
   QUASAR_TEXTURE_LINEAR_FORMATS = 1 << 3,
   QUASAR_TEXTURE_2D_VIEW_OF_3D = 1 << 4,
   QUASAR_TEXTURE_RGB96_LINEAR = 1 << 5,
};

static inline unsigned
quasar_texture_features(void)
{
   return (quasar_cached_integer("RADV_XCLIPSE_MINLOD", "debug.radv_xclipse_minlod", 10, 0) == 1 ? QUASAR_TEXTURE_MIN_LOD : 0) |
          (quasar_cached_integer("RADV_XCLIPSE_MINMAX", "debug.radv_xclipse_minmax", 10, 0) == 1 ? QUASAR_TEXTURE_MINMAX : 0) |
          (quasar_cached_integer("RADV_XCLIPSE_FILTER3D", "debug.radv_xclipse_filter3d", 10, 0) == 1 ? QUASAR_TEXTURE_FILTER_3D : 0) |
          (quasar_cached_integer("RADV_XCLIPSE_LINEAR_FORMATS", "debug.radv_xclipse_linear_formats", 10, 0) == 1 ? QUASAR_TEXTURE_LINEAR_FORMATS : 0) |
          (quasar_cached_integer("RADV_XCLIPSE_2D_VIEW_OF_3D", "debug.radv_xclipse_2d_view_of_3d", 10, 0) == 1 ? QUASAR_TEXTURE_2D_VIEW_OF_3D : 0) |
          (quasar_cached_integer("RADV_XCLIPSE_RGB96_LINEAR", "debug.radv_xclipse_rgb96_linear", 10, 0) == 1 ? QUASAR_TEXTURE_RGB96_LINEAR : 0);
}

/* Temporary compatibility switch for diagnosing Xclipse GFX11 sampling.
 * Disabling it skips both optional sampling rewrites and gather-offset lowering. */
static inline bool
quasar_xclipse_sampling_enabled(void)
{
   return quasar_cached_integer("RADV_XCLIPSE_SAMPLING", "debug.radv_xclipse_sampling", 10, 1) != 0;
}

const char *quasar_cache_option(const char *name, const char *(*query)(const char *));
const char *quasar_cached_environment(const char *name);
void quasar_cache_set_path(const char *path);
const char *quasar_cache_path(void);
#ifdef __cplusplus
}
#endif
#endif
