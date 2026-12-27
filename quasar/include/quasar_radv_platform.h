/* SPDX-License-Identifier: MIT */
#ifndef QUASAR_RADV_PLATFORM_H
#define QUASAR_RADV_PLATFORM_H
#include <stdbool.h>
#include <stdint.h>
#include "quasar_device_contract.h"
struct radeon_info;
struct ac_pm4_state;
struct quasar_queue_policy {
   unsigned context_registers;
   bool restore_context, restore_context_540, restore_cvc, cache_gl2, keep_perfmon, disable_clear_state;
};
struct quasar_queue_policy quasar_queue_policy(const struct radeon_info *info);
void quasar_queue_restore_context(struct ac_pm4_state *pm4, const struct quasar_queue_policy *policy);
void quasar_queue_restore_power(struct ac_pm4_state *pm4, const struct quasar_queue_policy *policy);

enum quasar_context_event { QUASAR_CONTEXT_NGG, QUASAR_CONTEXT_STAGES };
struct quasar_context_write { uint32_t address, value; };
unsigned quasar_context_overrides(enum quasar_soc model, enum quasar_context_event event, uint32_t value,
                                  struct quasar_context_write *write);
bool quasar_draw_needs_vgt_barrier(enum quasar_soc model, bool previous_culling);
#endif
