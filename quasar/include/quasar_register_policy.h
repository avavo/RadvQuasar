/* SPDX-License-Identifier: MIT */
#ifndef QUASAR_REGISTER_POLICY_H
#define QUASAR_REGISTER_POLICY_H
#include <stdbool.h>
#include <stdint.h>

struct quasar_register_window { uint32_t opcode, base; };
static inline uint32_t
quasar_register_preamble_offset(uint32_t bytes, uint32_t opcode, bool enabled,
                                const struct quasar_register_window *windows, unsigned count,
                                uint32_t (*translate)(uint32_t, uint32_t))
{
   if (enabled) {
      for (unsigned i = 0; i < count; ++i)
         if (windows[i].opcode == opcode)
            return 4 * translate(windows[i].base, bytes / 4);
   }
   return bytes;
}

enum quasar_color_register_layout {
   QUASAR_COLOR_REG_LEGACY, QUASAR_COLOR_REG_COMPACT,
   QUASAR_COLOR_REG_EXTENDED, QUASAR_COLOR_REG_PACKED64,
};
static inline enum quasar_color_register_layout
quasar_color_register_layout(unsigned generation, unsigned extended_first,
                              unsigned packed_generation, bool compact)
{
   if (compact) return QUASAR_COLOR_REG_COMPACT;
   if (generation >= extended_first) return QUASAR_COLOR_REG_EXTENDED;
   return generation == packed_generation ? QUASAR_COLOR_REG_PACKED64 : QUASAR_COLOR_REG_LEGACY;
}

struct quasar_register_route { uint32_t address; bool uconfig; };
static inline struct quasar_register_route
quasar_gs_output_route(unsigned generation, unsigned modern, unsigned mapping,
                       uint32_t modern_address, uint32_t mapped_address, uint32_t legacy_address)
{
   if (generation >= modern)
      return (struct quasar_register_route){modern_address, true};
   if (mapping >= 5)
      return (struct quasar_register_route){mapped_address, true};
   return (struct quasar_register_route){legacy_address, false};
}
static inline uint32_t
quasar_register_packet_word(uint32_t mapped_offset, unsigned index)
{
   const uint32_t index_mask = UINT32_C(0xf0000000);
   return mapped_offset | (((uint32_t)index << 28) & index_mask);
}
#ifdef __cplusplus
extern "C" {
#endif
int ac_xclipse_runcheck(void);
void ac_mgfx2_mapovr_parse(void);
bool ac_mgfx2_regmap_validate(void);
void ac_mgfx2_regmap_set_level(uint32_t level);
void ac_xclipse_set_titan_map(bool enabled);
void ac_mgfx2_report_split_run(uint32_t base, uint32_t address, uint32_t count,
                              uint32_t first, uint32_t actual, uint32_t index);
#ifdef __cplusplus
}
#endif
#endif
