/* SPDX-License-Identifier: MIT */
#define _POSIX_C_SOURCE 200809L
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "quasar_device_contract.h"
#include "quasar_options.h"
#include "xclipse_profile.h"

static void set_model(const char *model)
{
#ifdef _WIN32
   assert(_putenv_s("QUASAR_SOC_MODEL", model ? model : "") == 0);
#else
   assert((model ? setenv("QUASAR_SOC_MODEL", model, 1) : unsetenv("QUASAR_SOC_MODEL")) == 0);
#endif
}

int main(void)
{
   char value[5];
   set_model(NULL);
   assert(quasar_read_property("ro.soc.model", value, sizeof(value)) == 0);
   set_model("s5e8855");
   assert(quasar_read_property("ro.soc.model", value, sizeof(value)) == 4);
   assert(!strcmp(value, "s5e" "8"));
   assert(quasar_read_property("other.property", value, sizeof(value)) == 0);
   assert(quasar_soc_identify(0x73a0, 0, "s5e8855") == QUASAR_SOC_540);
   assert(xclipse_profile_for_current_device() == xclipse_profile_xclipse540());
   set_model(NULL);
   puts("Linux SoC fallback and Xclipse 540 policy passed");
   return 0;
}
