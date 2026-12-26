/* SPDX-License-Identifier: MIT */
#ifndef QUASAR_SUBMIT_POLICY_H
#define QUASAR_SUBMIT_POLICY_H

#include "quasar_device_contract.h"

/* The Samsung kernel accepts at most 16 IBs in an Xclipse submission. */
static inline unsigned
quasar_submit_capacity(enum quasar_soc model, unsigned maximum, unsigned preambles, unsigned postambles)
{
   const unsigned limit = quasar_soc_is_supported_xclipse(model) && maximum > 16 ? 16 : maximum;
   if (preambles >= limit || postambles >= limit - preambles)
      return 0;
   return limit - preambles - postambles;
}

#endif
