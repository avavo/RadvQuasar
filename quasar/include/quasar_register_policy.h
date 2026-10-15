/* SPDX-License-Identifier: MIT */
#ifndef QUASAR_REGISTER_POLICY_H
#define QUASAR_REGISTER_POLICY_H
#include <stdbool.h>
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
int ac_xclipse_runcheck(void);
void ac_mgfx2_mapovr_parse(void);
bool ac_mgfx2_regmap_validate(void);
void ac_mgfx2_regmap_set_level(uint32_t level);
void ac_mgfx2_report_split_run(uint32_t base, uint32_t address, uint32_t count,
                              uint32_t first, uint32_t actual, uint32_t index);
#ifdef __cplusplus
}
#endif
#endif
