/*
 * Copyright 2026 Quasar project contributors
 * SPDX-License-Identifier: MIT
 */
#ifndef AC_MGFX2_REGMAP_H
#define AC_MGFX2_REGMAP_H
#include <stdint.h>
#include <stdbool.h>
#include <stdlib.h>
#include "sid.h"
#include "quasar_register_map.h"
#include "ac_titan_kmap.h"
#ifdef __cplusplus
extern "C" {
#endif
int ac_xclipse_runcheck(void);
extern bool ac_mgfx2_regmap_active;
/* The compact register path also supports TITAN's distinct M1 kernel map. */
extern bool ac_xclipse_titan_map;
void ac_xclipse_set_titan_map(bool enabled);
extern uint32_t ac_mgfx2_regmap_level;
extern bool ac_mgfx2_regmap_suppress;
extern int ac_mgfx2_cb_ext_slot;
extern int ac_mgfx2_cb_view_slot;
#define AC_MGFX2_MAPOVR_MAX 16
extern int ac_mgfx2_mapovr_n;
extern uint32_t ac_mgfx2_mapovr_src[AC_MGFX2_MAPOVR_MAX];
extern uint32_t ac_mgfx2_mapovr_dst[AC_MGFX2_MAPOVR_MAX];
void ac_mgfx2_regmap_set_level(uint32_t level);
void ac_mgfx2_mapovr_parse(void);
bool ac_mgfx2_regmap_validate(void);
void ac_mgfx2_report_split_run(uint32_t base, uint32_t dw, uint32_t num, uint32_t d0, uint32_t dk, uint32_t k);
static inline uint32_t ac_mgfx2_kmap_level(void) { return 3; }
static inline bool ac_mgfx2_db_active(void) {
   return ac_mgfx2_regmap_active && ac_mgfx2_regmap_level >= 10;
}
static inline uint32_t ac_mgfx2_ctx_dw(uint32_t dw) {
   for (int i = 0; i < ac_mgfx2_mapovr_n; i++)
      if (ac_mgfx2_mapovr_src[i] == dw) return ac_mgfx2_mapovr_dst[i];
   return ac_xclipse_titan_map ? ac_titan_kmap_ctx(dw) : quasar_register_translate(QUASAR_REGISTER_CONTEXT, dw);
}
static inline uint32_t ac_mgfx2_sh_dw(uint32_t dw) {
   return ac_xclipse_titan_map ? ac_titan_kmap_sh(dw) : quasar_register_translate(QUASAR_REGISTER_SHADER, dw);
}
static inline bool ac_mgfx2_sh_suppressed(uint32_t reg) {
   if (!ac_mgfx2_regmap_active || ac_mgfx2_regmap_level < 2 || !ac_mgfx2_regmap_suppress) return false;
   uint32_t dw = (reg - SI_SH_REG_OFFSET) >> 2;
   return dw == 0x087 || dw == 0x081;
}
static inline bool ac_mgfx2_preamble_remap(void) {
   static int cached = -1;
   if (cached < 0) {
      const char *value = getenv("RADV_XCLIPSE_PREMAP");
      cached = value && value[0] ? atoi(value) != 0 : 1;
   }
   return cached != 0;
}
static inline uint32_t ac_mgfx2_remap_dw_quiet(uint32_t base, uint32_t dw) {
   if (!ac_mgfx2_regmap_active) return dw;
   if (base == SI_CONTEXT_REG_OFFSET) return ac_mgfx2_ctx_dw(dw);
   if (base == SI_SH_REG_OFFSET) return ac_mgfx2_sh_dw(dw);
   if (base == CIK_UCONFIG_REG_OFFSET)
      return ac_xclipse_titan_map ? ac_titan_kmap_ucfg(dw) : quasar_register_translate(QUASAR_REGISTER_USER, dw);
   return dw;
}
static inline uint32_t ac_mgfx2_remap_dw(uint32_t base, uint32_t dw) {
   return ac_mgfx2_remap_dw_quiet(base, dw);
}
static inline void ac_mgfx2_check_run(uint32_t base, uint32_t dw, uint32_t num) {
   if (!ac_xclipse_runcheck() || !ac_mgfx2_regmap_active || num < 2) return;
   if (base == SI_CONTEXT_REG_OFFSET && dw == 0x10f) return;
   uint32_t d0 = ac_mgfx2_remap_dw_quiet(base, dw);
   for (uint32_t k = 1; k < num; k++) {
      uint32_t dk = ac_mgfx2_remap_dw_quiet(base, dw + k);
      if (dk != d0 + k) {
         ac_mgfx2_report_split_run(base, dw, num, d0, dk, k);
         return;
      }
   }
}
#ifdef __cplusplus
}
#endif
#endif
