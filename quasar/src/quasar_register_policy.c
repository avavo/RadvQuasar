/* SPDX-License-Identifier: MIT */
#include "quasar_register_map.h"
#include "ac_titan_kmap.h"
#include "quasar_register_policy.h"
#include "quasar_options.h"
#include "quasar_diagnostics.h"
#include <stdbool.h>
#include <stdlib.h>
#include <stdatomic.h>

bool ac_mgfx2_regmap_active;
bool ac_xclipse_titan_map;

void
ac_xclipse_set_titan_map(bool enabled)
{
   ac_xclipse_titan_map = enabled;
}
uint32_t ac_mgfx2_regmap_level;
bool ac_mgfx2_regmap_suppress = true;
int ac_mgfx2_cb_ext_slot = -1;
int ac_mgfx2_cb_view_slot = -1;
uint32_t ac_mgfx2_regmap_hits;
int ac_mgfx2_mapovr_n;
uint32_t ac_mgfx2_mapovr_src[16];
uint32_t ac_mgfx2_mapovr_dst[16];

int
ac_xclipse_runcheck(void)
{
   static atomic_int setting = ATOMIC_VAR_INIT(-1);
   int result = atomic_load_explicit(&setting, memory_order_acquire);
   if (result < 0) {
      int enabled = quasar_option_integer("RADV_XCLIPSE_RUNCHECK", "debug.radv_xclipse_runcheck", 10, 0, NULL) != 0;
      int expected = -1;
      atomic_compare_exchange_strong_explicit(&setting, &expected, enabled, memory_order_release, memory_order_relaxed);
      result = atomic_load_explicit(&setting, memory_order_acquire);
   }
   return result;
}

void
ac_mgfx2_mapovr_parse(void)
{
   ac_mgfx2_mapovr_n = 0;
   const char *cursor = getenv("RADV_XCLIPSE_MAPOVR");
   if (!cursor)
      return;
   while (*cursor && ac_mgfx2_mapovr_n < 16) {
      char *tail;
      unsigned long source = strtoul(cursor, &tail, 16);
      if (cursor == tail || *tail != ':' || source >= 1024)
         break;
      cursor = tail + 1;
      unsigned long target = strtoul(cursor, &tail, 16);
      if (cursor == tail || target >= 1024 || (*tail && *tail != ','))
         break;
      unsigned entry = ac_mgfx2_mapovr_n++;
      ac_mgfx2_mapovr_src[entry] = source;
      ac_mgfx2_mapovr_dst[entry] = target;
      cursor = *tail ? tail + 1 : tail;
   }
}

static uint32_t
policy_address(unsigned space, uint32_t address)
{
   if (space == QUASAR_REGISTER_CONTEXT) {
      for (int i = 0; i < ac_mgfx2_mapovr_n; ++i)
         if (address == ac_mgfx2_mapovr_src[i])
            return ac_mgfx2_mapovr_dst[i];
   }
   if (ac_xclipse_titan_map) {
      switch (space) {
      case QUASAR_REGISTER_CONTEXT: return ac_titan_kmap_ctx(address);
      case QUASAR_REGISTER_SHADER: return ac_titan_kmap_sh(address);
      case QUASAR_REGISTER_USER: return ac_titan_kmap_ucfg(address);
      }
   }
   return quasar_register_translate(space, address);
}

bool
ac_mgfx2_regmap_validate(void)
{
   for (unsigned space = 0; space < 3; ++space) {
      uint32_t occupied[32] = {0};
      for (uint32_t address = 0; address < 1024; ++address) {
         uint32_t target = policy_address(space, address);
         if (target >= 1024)
            return false;
         if (target == address)
            continue;
         uint32_t bit = 1u << (target % 32);
         if (occupied[target / 32] & bit)
            return false;
         occupied[target / 32] |= bit;
      }
   }
   return true;
}

void
ac_mgfx2_regmap_set_level(uint32_t level)
{
   ac_mgfx2_mapovr_parse();
   ac_mgfx2_regmap_active = level && ac_mgfx2_regmap_validate();
   ac_mgfx2_regmap_level = ac_mgfx2_regmap_active ? level : 0;
}

void
ac_mgfx2_report_split_run(uint32_t base, uint32_t address, uint32_t count,
                          uint32_t first, uint32_t actual, uint32_t index)
{
   QUASAR_TRACE("register run base=%x start=%x count=%u index=%u mapped=%x expected=%x",
                base, address, count, index, actual, first + index);
}
