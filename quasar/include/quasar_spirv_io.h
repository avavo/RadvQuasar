/* SPDX-License-Identifier: MIT */
#ifndef QUASAR_SPIRV_IO_H
#define QUASAR_SPIRV_IO_H
#include <stddef.h>
#include "compiler/shader_enums.h"
#include "compiler/spirv/spirv.h"

enum quasar_spirv_io_field { QUASAR_SPIRV_IO_VIEW, QUASAR_SPIRV_IO_VERTEX, QUASAR_SPIRV_IO_GS_COPY };
struct quasar_spirv_io_rule {
   unsigned decoration;
   mesa_shader_stage stage;
   enum quasar_spirv_io_field field;
   const char *error;
};
static inline const struct quasar_spirv_io_rule *
quasar_spirv_io_rule(unsigned decoration)
{
   static const struct quasar_spirv_io_rule rules[] = {
      {SpvDecorationPerViewNV, MESA_SHADER_MESH, QUASAR_SPIRV_IO_VIEW,
       "PerViewNV decoration only allowed in Mesh shaders"},
      {SpvDecorationPerVertexKHR, MESA_SHADER_FRAGMENT, QUASAR_SPIRV_IO_VERTEX,
       "PerVertexKHR decoration only allowed in Fragment shaders"},
      {SpvDecorationPassthroughNV, MESA_SHADER_GEOMETRY, QUASAR_SPIRV_IO_GS_COPY,
       "passthrough input requires a geometry stage"},
   };
   for (unsigned i = 0; i < sizeof(rules) / sizeof(rules[0]); ++i)
      if (rules[i].decoration == decoration) return &rules[i];
   return NULL;
}
#endif
