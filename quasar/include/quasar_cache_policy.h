/* SPDX-License-Identifier: MIT */
#ifndef QUASAR_CACHE_POLICY_H
#define QUASAR_CACHE_POLICY_H
#include <stdbool.h>
#include <stddef.h>
#ifdef __cplusplus
extern "C" {
#endif
typedef void (*quasar_fingerprint_sink)(void *context, const void *data, size_t bytes);
bool quasar_fingerprint_records(const char *const *records, size_t count, quasar_fingerprint_sink sink, void *context);
bool quasar_environment_fingerprint(quasar_fingerprint_sink sink, void *context);
void quasar_cache_choose_path(const void *module_address);
#ifdef __cplusplus
}
#endif
#endif
