/* SPDX-License-Identifier: MIT */
#ifndef QUASAR_GPU_POLICY_H
#define QUASAR_GPU_POLICY_H
#include <stdbool.h>
#include <stdint.h>

/* MSAA DCC can hang the Xclipse color block, even with FMASK. */
static inline bool
quasar_gpu_xclipse_dcc_safe(bool xclipse, unsigned samples)
{
   return !xclipse || samples <= 1;
}

static inline bool
quasar_gpu_cpdma_metadata(bool xclipse530, int requested)
{
   return xclipse530 && (requested < 0 || requested == 1);
}

/* Bound code growth on the intermediate models. The 940 compute path keeps
 * its separate partial-unroll policy. A nonnegative override takes precedence. */
static inline unsigned
quasar_gpu_unroll_cost(bool xclipse530, bool xclipse540, bool xclipse920,
                       bool compute, int requested)
{
   if (requested >= 0)
      return (unsigned)requested;
   if (xclipse530)
      return 64;
   return compute && (xclipse540 || xclipse920) ? 32 : 0;
}

/* The reference descriptor path keeps small mip chains on exact filtering. */
static inline bool
quasar_gpu_exact_small_mips(bool xclipse, bool enabled, unsigned levels, unsigned width, unsigned height)
{
   return xclipse && enabled && levels > 1 && width > 0 && height > 0 && width <= 256 && height <= 256;
}

struct quasar_gpu_encoding {
   bool modern_core;
   unsigned descriptor_level;
};

static inline bool
quasar_gpu_packed_local_ids(unsigned isa, unsigned packed_since, bool graphics,
                            unsigned family, unsigned accelerator_since)
{
   if (isa >= packed_since)
      return true;
   if (graphics)
      return false;
   return family >= accelerator_since;
}

static inline bool
quasar_gpu_uses_modern_geometry(unsigned generation, unsigned first, bool geometry_engine)
{
   const unsigned geometry_generation = geometry_engine ? first : generation;
   return geometry_generation >= first;
}

static inline bool
quasar_gpu_streamout_supported(unsigned generation, unsigned first, bool geometry_engine)
{
   return quasar_gpu_uses_modern_geometry(generation, first, geometry_engine);
}

/* ARIEL and VOYAGER need shader-side FLAT_SCRATCH initialization on the
 * hybrid ISA. TITAN and MAGELLAN supply it through the command processor.
 */
static inline bool
quasar_xclipse_scratch_init(bool gfx11_isa, bool ariel, bool voyager)
{
   return voyager || (gfx11_isa && ariel);
}

static inline bool
quasar_gpu_dcc_msaa_supported(unsigned samples, unsigned generation, unsigned without_fmask,
                              bool fmask)
{
   if (samples <= 1)
      return true;
   return fmask || generation >= without_fmask;
}

enum quasar_geometry_lowering {
   QUASAR_GEOMETRY_PASSTHROUGH = 1u << 0,
   QUASAR_GEOMETRY_VIEWPORT_MASK = 1u << 1,
   QUASAR_GEOMETRY_VIEWPORT_SWIZZLE = 1u << 2,
   QUASAR_GEOMETRY_LOWERINGS = QUASAR_GEOMETRY_PASSTHROUGH |
                              QUASAR_GEOMETRY_VIEWPORT_MASK | QUASAR_GEOMETRY_VIEWPORT_SWIZZLE,
};

static inline bool
quasar_gpu_geometry_lowering(unsigned lowering)
{
   return lowering && (QUASAR_GEOMETRY_LOWERINGS & lowering) == lowering;
}

enum quasar_texture_capability {
   QUASAR_TEXTURE_BC = 1u << 0, QUASAR_TEXTURE_ETC2 = 1u << 1, QUASAR_TEXTURE_ASTC = 1u << 2,
};

static inline unsigned
quasar_gpu_texture_capabilities(bool hybrid, bool native_etc2, bool native_astc,
                                bool decoded_bc, bool decoded_etc2, bool decoded_astc)
{
   const unsigned hardware = (!hybrid ? QUASAR_TEXTURE_BC : 0) |
                             (native_etc2 ? QUASAR_TEXTURE_ETC2 : 0) |
                             (native_astc ? QUASAR_TEXTURE_ASTC : 0);
   const unsigned converted = (decoded_bc ? QUASAR_TEXTURE_BC : 0) |
                              (decoded_etc2 ? QUASAR_TEXTURE_ETC2 : 0) |
                              (decoded_astc ? QUASAR_TEXTURE_ASTC : 0);
   return hardware | converted;
}

static inline uint32_t
quasar_gpu_tiling_config(uint32_t reported, int requested, bool compute_only)
{
   const uint32_t selected = requested >= 0 ? (uint32_t)requested : reported;
   return compute_only ? 0 : selected;
}

static inline bool
quasar_gpu_resource_level(unsigned command_level, unsigned first_level, unsigned next_level,
                          bool special_family, bool hybrid)
{
   if (hybrid)
      return false;
   return special_family || (command_level >= first_level && command_level < next_level);
}

static inline uint64_t
quasar_gpu_cmask_bytes(uint64_t bytes, bool hybrid, unsigned samples)
{
   return hybrid && samples > 1 ? 0 : bytes;
}

static inline bool
quasar_gpu_disable_blend_hints(bool hybrid, bool native_hints, bool dual_source)
{
   const unsigned reason = (hybrid && !native_hints) | ((unsigned)dual_source << 1);
   return reason != 0;
}

static inline uint32_t
quasar_gpu_program_high(uint64_t address)
{
   return (uint32_t)(address / (UINT64_C(1) << 40)) & UINT32_C(0xff);
}

static inline void
quasar_gpu_descriptor_lod(uint32_t words[8], bool modern, unsigned mip, unsigned lod)
{
   const struct { unsigned word, shift, mask, value; } legacy[] = {
      {1, 8, 0xfff, lod}, {5, 4, 0xf, mip},
   }, current[] = {
      {1, 16, 0xf, mip}, {5, 27, 0x1f, lod}, {6, 0, 0x7f, lod >> 5},
   };
   if (modern) {
      for (unsigned i = 0; i < sizeof(current) / sizeof(current[0]); ++i)
         words[current[i].word] |= (current[i].value & current[i].mask) << current[i].shift;
   } else {
      for (unsigned i = 0; i < sizeof(legacy) / sizeof(legacy[0]); ++i)
         words[legacy[i].word] |= (legacy[i].value & legacy[i].mask) << legacy[i].shift;
   }
}

static inline struct quasar_gpu_encoding
quasar_gpu_encoding(unsigned state_level, unsigned modern_level, bool default_core,
                    bool configurable, int core_request, int descriptor_request)
{
   struct quasar_gpu_encoding result = {default_core, state_level};
   if (configurable) {
      switch (core_request) {
      case 0: result.modern_core = false; break;
      case 11: result.modern_core = true; break;
      }
   }
   result.descriptor_level = result.modern_core ? modern_level : state_level;
   if (configurable) {
      switch (descriptor_request) {
      case 10: result.descriptor_level = state_level; break;
      case 11: result.descriptor_level = modern_level; break;
      }
   }
   return result;
}

static inline bool
quasar_gpu_bool_override(bool current, int request)
{
   const bool values[2] = {false, true};
   return (unsigned)request < 2 ? values[request] : current;
}

enum quasar_nsa_boundary { QUASAR_NSA_KEEP, QUASAR_NSA_CONSUME, QUASAR_NSA_PAD };

static inline enum quasar_nsa_boundary
quasar_gpu_nsa_boundary(bool legacy_isa, bool pending_nsa, bool emitted_separator)
{
   static const enum quasar_nsa_boundary decisions[8] = {
      QUASAR_NSA_KEEP, QUASAR_NSA_KEEP, QUASAR_NSA_KEEP, QUASAR_NSA_KEEP,
      QUASAR_NSA_KEEP, QUASAR_NSA_KEEP, QUASAR_NSA_PAD, QUASAR_NSA_CONSUME,
   };
   return decisions[(legacy_isa << 2) | (pending_nsa << 1) | emitted_separator];
}

static inline uint32_t
quasar_gpu_legacy_cache_flags(bool store, uint32_t global, uint32_t load_bypass)
{
   const uint32_t access[2] = {global | load_bypass, global};
   return access[store];
}

enum quasar_msaa_layout { QUASAR_MSAA_STANDARD, QUASAR_MSAA_MGFX2, QUASAR_MSAA_HYBRID };

static inline enum quasar_msaa_layout
quasar_gpu_msaa_layout(bool hybrid, bool mgfx2, unsigned storage_samples)
{
   if (storage_samples <= 1) return QUASAR_MSAA_STANDARD;
   if (mgfx2) return QUASAR_MSAA_MGFX2;
   return hybrid ? QUASAR_MSAA_HYBRID : QUASAR_MSAA_STANDARD;
}

static inline uint32_t
quasar_gpu_msaa_attribute(uint32_t previous, enum quasar_msaa_layout layout,
                         unsigned sample_log2, unsigned fragment_log2, bool force_alpha)
{
   uint32_t fields;
   switch (layout) {
   case QUASAR_MSAA_MGFX2:
      fields = (sample_log2 & 7) | ((fragment_log2 & 7) << 3);
      break;
   case QUASAR_MSAA_HYBRID:
      fields = (fragment_log2 & 3) | ((uint32_t)force_alpha << 2) | (1u << 4);
      break;
   default:
      return previous;
   }
   return (previous & UINT32_C(0xfff00000)) | fields;
}

static inline bool
quasar_gpu_plain_msaa(bool hybrid, unsigned samples)
{
   return hybrid && samples > 1;
}

static inline void
quasar_gpu_msaa_descriptor(uint32_t words[8], bool hybrid, unsigned samples, bool fmask)
{
   if (fmask && quasar_gpu_plain_msaa(hybrid, samples)) {
      const uint32_t tail[2] = {(1u << 10) | 2u, 0};
      for (unsigned i = 0; i < 2; ++i) words[6 + i] = tail[i];
   }
}
#endif
