/* SPDX-License-Identifier: MIT */
#ifndef QUASAR_GPU_POLICY_H
#define QUASAR_GPU_POLICY_H
#include <stdbool.h>
#include <stdint.h>

struct quasar_gpu_encoding {
   bool modern_core;
   unsigned descriptor_level;
};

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
