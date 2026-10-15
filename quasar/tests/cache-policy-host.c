/* SPDX-License-Identifier: MIT */
#include "quasar_cache_policy.h"
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void digest(void *context, const void *data, size_t size)
{
   uint64_t *hash = context; const uint8_t *bytes = data;
   for (size_t i = 0; i < size; ++i) *hash = (*hash ^ bytes[i]) * UINT64_C(1099511628211);
}
static uint64_t fingerprint(const char *const *records, size_t count)
{
   uint64_t hash = UINT64_C(14695981039346656037);
   assert(quasar_fingerprint_records(records, count, digest, &hash));
   return hash;
}
int main(void)
{
   const char *first[] = {"RADV_B=2", "ACO_A=1", "NIR_C=3"};
   const char *second[] = {"NIR_C=3", "RADV_B=2", "ACO_A=1"};
   assert(fingerprint(first, 3) == fingerprint(second, 3));
   const char *combined[] = {"RADV_B=2ACO_A=1NIR_C=3"};
   assert(fingerprint(first, 3) != fingerprint(combined, 1));
   char storage[768][32]; const char *records[768];
   for (unsigned i = 0; i < 768; ++i) { snprintf(storage[i], sizeof(storage[i]), "RADV_TEST_%u=%u", i, i); records[i] = storage[i]; }
   uint64_t before = fingerprint(records, 768);
   strcpy(storage[767], "RADV_TEST_767=changed");
   assert(before != fingerprint(records, 768));
   const char *invalid[] = {NULL};
   assert(!quasar_fingerprint_records(invalid, 1, digest, &before));
   assert(!quasar_fingerprint_records(NULL, 1, digest, &before));
   assert(!quasar_fingerprint_records(first, 3, NULL, &before));
   assert(fingerprint(NULL, 0));
   const char *variable = "RADV_QUASAR_FINGERPRINT_TEST_20261014";
   _putenv_s(variable, "one"); before = 0;
   assert(quasar_environment_fingerprint(digest, &before));
   _putenv_s(variable, "two"); uint64_t after = 0;
   assert(quasar_environment_fingerprint(digest, &after));
   assert(before != after); _putenv_s(variable, "");
   puts("PASS cache_policy order_independence=PASS length_framing=PASS records=768 tail_changes_hashed=PASS environment_changes_hashed=PASS");
   return 0;
}
