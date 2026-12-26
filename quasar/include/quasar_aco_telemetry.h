/* SPDX-License-Identifier: MIT */
#ifndef QUASAR_ACO_TELEMETRY_H
#define QUASAR_ACO_TELEMETRY_H
#include <stdint.h>
void quasar_aco_telemetry_begin(unsigned stage);
void quasar_aco_telemetry_record(unsigned vgprs, unsigned sgprs, unsigned wave_size,
                                 unsigned code_bytes, unsigned spilled_vgprs,
                                 unsigned spilled_sgprs, const void *code, uint64_t code_size);
#endif
