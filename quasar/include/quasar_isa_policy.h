/* SPDX-License-Identifier: MIT */
#ifndef QUASAR_ISA_POLICY_H
#define QUASAR_ISA_POLICY_H
#include <stdbool.h>
#include <stdint.h>

enum quasar_isa_permission {
   QUASAR_ISA_PAIR_VALU = 1u << 0,
   QUASAR_ISA_DELAY_HINT = 1u << 1,
   QUASAR_ISA_LEGACY_MESSAGE = 1u << 2,
   QUASAR_ISA_SPLIT_WAVE64 = 1u << 3,
   QUASAR_ISA_EXEC_WAR = 1u << 4,
   QUASAR_ISA_DEVICE_LOAD_DLC = 1u << 5,
   QUASAR_ISA_COHERENT_LOAD_DLC = 1u << 6,
   QUASAR_ISA_EXPLICIT = 1u << 30,
};

static inline uint32_t
quasar_isa_policy(bool modern_encoding, bool hybrid_core, bool enable_delay)
{
   uint32_t result = QUASAR_ISA_EXPLICIT;
   if (modern_encoding) {
      if (hybrid_core)
         result |= QUASAR_ISA_LEGACY_MESSAGE;
      else
         result |= QUASAR_ISA_PAIR_VALU;
      if (!hybrid_core || enable_delay)
         result |= QUASAR_ISA_DELAY_HINT;
   }
   return result;
}

static inline uint32_t
quasar_isa_resolve(uint32_t requested, bool modern_encoding, bool legacy_message)
{
   uint32_t result = requested & QUASAR_ISA_EXPLICIT ? requested : QUASAR_ISA_DELAY_HINT;
   if (!modern_encoding)
      result &= ~(QUASAR_ISA_PAIR_VALU | QUASAR_ISA_DELAY_HINT);
   if (legacy_message)
      result |= QUASAR_ISA_LEGACY_MESSAGE;
   return result;
}

static inline bool
quasar_isa_full_wave_permute_allowed(uint32_t permissions)
{
   return !(permissions & QUASAR_ISA_SPLIT_WAVE64);
}

static inline bool
quasar_isa_pairing_allowed(uint32_t permissions, unsigned wave_size)
{
   return wave_size == 32 && (permissions & QUASAR_ISA_PAIR_VALU);
}
#endif
