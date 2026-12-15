/*
 * Copyright © 2016 Red Hat.
 * Copyright © 2016 Bas Nieuwenhuizen
 *
 * based in part on anv driver which is:
 * Copyright © 2015 Intel Corporation
 *
 * SPDX-License-Identifier: MIT
 */
#ifndef QUASAR_SHADER_CONTRACT_H
#define QUASAR_SHADER_CONTRACT_H
#include <stdint.h>

struct quasar_descriptor_encoding { uint32_t generation; };
struct quasar_shader_hardware_key {
   uint32_t address32_hi;
   uint32_t instr_prefetch_distance : 8;
   uint32_t rbplus_allowed : 1;
   uint32_t address_prt_wa_control_bit : 8;
   uint32_t gfx11_isa : 1;
   uint32_t xclipse940 : 1;
   uint32_t xclipse540 : 1;
   uint32_t gfx11_ge : 1;
   uint32_t xclipse_query_mem : 1;
   uint32_t xclipse920 : 1;
   uint32_t xclipse530 : 1;
   uint32_t reserved : 8;
};
struct quasar_texture_pipeline_key { uint32_t space, program, codec; };
#endif
