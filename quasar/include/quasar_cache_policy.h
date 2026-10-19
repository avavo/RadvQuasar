/* SPDX-License-Identifier: MIT */
#ifndef QUASAR_CACHE_POLICY_H
#define QUASAR_CACHE_POLICY_H
#include <stdbool.h>
#include <stddef.h>
static inline bool
quasar_cache_default_disabled(bool android, bool build_disabled, const char *private_path)
{
   return build_disabled || (android && private_path == NULL);
}
#ifdef __cplusplus
extern "C" {
#endif
typedef void (*quasar_fingerprint_sink)(void *context, const void *data, size_t bytes);
bool quasar_fingerprint_records(const char *const *records, size_t count, quasar_fingerprint_sink sink, void *context);
bool quasar_environment_fingerprint(quasar_fingerprint_sink sink, void *context);
bool quasar_cache_platform_fingerprint(bool platform_device, quasar_fingerprint_sink sink, void *context);
void quasar_cache_platform_path(bool platform_device, const void *module_address);
bool quasar_module_name_matches(const char *path, const char *name);
bool quasar_module_loaded(const char *name);
void quasar_cache_choose_path(const void *module_address);
#ifdef __cplusplus
}
#endif
#endif
