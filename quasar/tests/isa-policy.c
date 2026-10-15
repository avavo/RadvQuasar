/* SPDX-License-Identifier: MIT */
#include "quasar_isa_policy.h"
#include <stdio.h>
int main(void)
{
   unsigned cases = 0;
   for (unsigned modern = 0; modern < 2; ++modern)
   for (unsigned hybrid = 0; hybrid < 2; ++hybrid)
   for (unsigned delay = 0; delay < 2; ++delay) {
      uint32_t policy = quasar_isa_policy(modern, hybrid, delay);
      for (unsigned wave = 1; wave <= 128; ++wave) {
         if (quasar_isa_pairing_allowed(policy, wave) != (modern && !hybrid && wave == 32))
            return 1;
         ++cases;
      }
      if (!!(policy & QUASAR_ISA_DELAY_HINT) != (modern && (!hybrid || delay))) return 2;
      if (!!(policy & QUASAR_ISA_LEGACY_MESSAGE) != (modern && hybrid)) return 3;
      if (!quasar_isa_full_wave_permute_allowed(policy) ||
          quasar_isa_full_wave_permute_allowed(policy | QUASAR_ISA_SPLIT_WAVE64)) return 7;
      if (quasar_isa_resolve(policy, modern, modern && hybrid) != policy) return 4;
   }
   if (quasar_isa_resolve(0, false, false) != 0) return 5;
   if (quasar_isa_resolve(0, true, false) != QUASAR_ISA_DELAY_HINT) return 6;
   puts("PASS isa_policy wave_cases=1024 delay_matrix=PASS legacy_messages=PASS default_compatibility=PASS");
   return cases != 1024;
}
