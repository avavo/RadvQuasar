/* SPDX-License-Identifier: MIT */
#ifndef QUASAR_DEVICE_CONTRACT_H
#define QUASAR_DEVICE_CONTRACT_H
#include <stdbool.h>
#include <stdint.h>
#include <string.h>

enum { QUASAR_DRM_FAMILY_SGPU = 0x93 };

enum quasar_soc {
   QUASAR_SOC_OTHER = 0, QUASAR_SOC_920 = 1, QUASAR_SOC_530 = 2,
   QUASAR_SOC_940 = 3, QUASAR_SOC_540 = 4, QUASAR_SOC_550 = 5,
   QUASAR_SOC_950 = 6, QUASAR_SOC_960 = 7, QUASAR_SOC_SGPU_UNKNOWN = 8,
   AC_XCLIPSE_NONE = QUASAR_SOC_OTHER, AC_XCLIPSE_940 = QUASAR_SOC_940,
   AC_XCLIPSE_540 = QUASAR_SOC_540, AC_XCLIPSE_920 = QUASAR_SOC_920,
   AC_XCLIPSE_530 = QUASAR_SOC_530,
   AC_XCLIPSE_550 = QUASAR_SOC_550, AC_XCLIPSE_950 = QUASAR_SOC_950,
   AC_XCLIPSE_960 = QUASAR_SOC_960,
   AC_XCLIPSE_UNKNOWN = QUASAR_SOC_SGPU_UNKNOWN,
};

static inline bool
quasar_soc_is_supported_xclipse(enum quasar_soc model)
{
   return model == QUASAR_SOC_940 || model == QUASAR_SOC_540 ||
          model == QUASAR_SOC_920 || model == QUASAR_SOC_530 ||
          model == QUASAR_SOC_550 || model == QUASAR_SOC_950 || model == QUASAR_SOC_960;
}

/* Vulkan forbids nested maps. Some compatibility layers nevertheless do it.
 * Keep the backing mapping alive until the final matching unmap on Xclipse.
 */
static inline bool
quasar_xclipse_map_release(enum quasar_soc model, uint32_t *count)
{
   return !quasar_soc_is_supported_xclipse(model) || !*count || --*count == 0;
}

static inline bool
quasar_device_accepts_drm(bool render_node, bool platform_bus, bool pci_bus,
                          unsigned vendor, unsigned native_vendor, unsigned virtual_vendor,
                          bool virtual_enabled)
{
   const bool native = platform_bus || (pci_bus && vendor == native_vendor);
   const bool virtual_gpu = virtual_enabled && pci_bus && vendor == virtual_vendor;
   return render_node && (native || virtual_gpu);
}

static inline unsigned
quasar_device_identification_family(unsigned reported, unsigned platform, unsigned compatible)
{
   return reported == platform ? compatible : reported;
}

static inline unsigned
quasar_device_identification_fallback(unsigned detected, unsigned unknown, unsigned compatible,
                                      bool platform_revision)
{
   return detected == unknown && platform_revision ? compatible : detected;
}

static inline enum quasar_soc
quasar_soc_identify(uint32_t device, uint32_t revision, const char *soc)
{
   static const struct { uint32_t device, mask, revision; const char *soc; enum quasar_soc model; } ids[] = {
      /* JimVulkan 1fb017bd: VOYAGER (VANGOGHLITE) and TITAN (MGFX1). */
      {0x73a0, 0xffff0000u, 0x00600000u, "s5e9925", QUASAR_SOC_920},
      {0x73a0, 0xffff0000u, 0x01300000u, "s5e8845", QUASAR_SOC_530},
      {0x73a0, 0xffff0000u, 0x02600000u, "s5e9945", QUASAR_SOC_940},
      /* JimVulkan/radv-xclipse 1fb017bd: Exynos 1580 / Xclipse 540 / ARIEL. */
      {0x73a0, 0xffff0000u, 0x02300000u, "s5e8855", QUASAR_SOC_540},
      /* TRITON, GALILEO and JUNO revisions from JimVulkan 1fb017bd. */
      {0x73a0, 0xffff0000u, 0x03300000u, "s5e8865", QUASAR_SOC_550},
      {0x73a0, 0xffff0000u, 0x03600000u, "s5e9955", QUASAR_SOC_950},
      {0x73a0, 0xffff0000u, 0x04600000u, "s5e9965", QUASAR_SOC_960},
   };
   if (device != 0x73a0)
      return QUASAR_SOC_OTHER;

   /* The kernel chip revision is authoritative when it identifies a known model. */
   for (unsigned i = 0; i < sizeof(ids) / sizeof(ids[0]); ++i)
      if ((revision & ids[i].mask) == ids[i].revision)
         return ids[i].model;

   /* Fall back to Android's SoC property if the kernel omits or changes its revision. */
   for (unsigned i = 0; i < sizeof(ids) / sizeof(ids[0]); ++i)
      if (soc && strcmp(soc, ids[i].soc) == 0)
         return ids[i].model;

   if (soc && strcmp(soc, "s5e9935") == 0)
      return QUASAR_SOC_920;

   return QUASAR_SOC_SGPU_UNKNOWN;
}

struct quasar_memory_contract { bool expose_vram; uint64_t largest_heap_kb; };
static inline struct quasar_memory_contract
quasar_device_memory(uint32_t device, bool dedicated, bool visible, uint64_t vram_kb, uint64_t gart_kb)
{
   const bool system_backed = device == 0x73a0 || !dedicated;
   return (struct quasar_memory_contract){visible && device != 0x73a0, system_backed ? gart_kb : vram_kb};
}

static inline bool
quasar_va32_contains(uint64_t address, uint64_t bytes, uint32_t upper)
{
   const uint64_t first = (uint64_t)upper << 32;
   if (address < first || (address >> 32) != upper) return false;
   return bytes <= UINT64_C(0x100000000) - (address - first);
}

static inline unsigned
quasar_memory_domain(unsigned requested, bool vram_present, unsigned vram, unsigned system)
{
   unsigned result = requested;
   if (!vram_present && (requested & vram)) result = (requested & ~vram) | system;
   return result;
}

enum quasar_bo_residency { QUASAR_BO_SUBMIT, QUASAR_BO_KERNEL, QUASAR_BO_VIRTUAL };
static inline enum quasar_bo_residency
quasar_bo_residency(bool virtual_bo, bool kernel_resident)
{
   return virtual_bo ? QUASAR_BO_VIRTUAL : kernel_resident ? QUASAR_BO_KERNEL : QUASAR_BO_SUBMIT;
}

static inline bool
quasar_import_kernel_resident(enum quasar_soc model, bool existing)
{
   /* A GPU model does not establish residency for an imported FD.
    * Preserve residency only when the caller has already established it.
    */
   (void)model;
   return existing;
}

static inline bool
quasar_image_needs_metadata(unsigned generation, unsigned first, unsigned last,
                           unsigned binding, bool linear)
{
   return generation >= first && generation < last && binding == 0 && !linear;
}

static inline unsigned
quasar_isa_level(unsigned command_level, unsigned modern_level, bool hybrid)
{
   const unsigned encodings[2] = {command_level, modern_level};
   return encodings[hybrid];
}
#endif
