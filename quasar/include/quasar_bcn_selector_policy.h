/* SPDX-License-Identifier: MIT */
#ifndef QUASAR_BCN_SELECTOR_POLICY_H
#define QUASAR_BCN_SELECTOR_POLICY_H

typedef int (*quasar_bcn_selector_is_one_fn)(const char *name);

/* Explicit Quasar BCn profiles must reach RADV. Otherwise the BCnShim remains
 * the package default, as selected by the user. */
static inline int
quasar_bcn_selector_use_legacy(quasar_bcn_selector_is_one_fn is_one)
{
   return is_one("QUASAR_BCN") || is_one("QUASAR_RAM") ||
          is_one("QUASAR_BCN_FIDELITY") ||
          is_one("QUASAR_BCN_LOW_MEMORY") ||
          is_one("QUASAR_BCN_EXTREME_MEMORY");
}

#endif
