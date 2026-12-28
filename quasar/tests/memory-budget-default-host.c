/* SPDX-License-Identifier: MIT */
#include "quasar_options.h"

int
main(void)
{
   return quasar_memory_limits_enabled() ? 0 : 1;
}
