/* SPDX-License-Identifier: MIT */
#ifndef QUASAR_OPTIONS_H
#define QUASAR_OPTIONS_H
#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>
#ifdef __cplusplus
extern "C" {
#endif
bool quasar_parse_u32(const char *text, int base, uint32_t *value);
size_t quasar_read_property(const char *name, char *value, size_t capacity);
uint32_t quasar_cached_u32(const char *environment, int base, uint32_t fallback);
bool quasar_parse_integer(const char *text, int base, int *value);
int quasar_option_integer(const char *environment, const char *property, int base,
                          int fallback, const char **source);
int quasar_cached_integer(const char *environment, const char *property, int base,
                           int fallback);
/* One texture and memory preset per driver process. */
static inline bool
quasar_ram_enabled(void)
{
   return quasar_cached_integer("QUASAR_RAM", NULL, 10, 0) == 1;
}

const char *quasar_cache_option(const char *name, const char *(*query)(const char *));
const char *quasar_cached_environment(const char *name);
void quasar_cache_set_path(const char *path);
const char *quasar_cache_path(void);
#ifdef __cplusplus
}
#endif
#endif
