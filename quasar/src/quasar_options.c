/* SPDX-License-Identifier: MIT */
#include "quasar_options.h"
#include <errno.h>
#include <ctype.h>
#include <limits.h>
#include <stdatomic.h>
#include <stdlib.h>
#include <string.h>
#ifdef __ANDROID__
#include <sys/system_properties.h>
#endif

static atomic_flag option_lock = ATOMIC_FLAG_INIT;
static void lock_options(void) { while (atomic_flag_test_and_set_explicit(&option_lock, memory_order_acquire)) {} }
static void unlock_options(void) { atomic_flag_clear_explicit(&option_lock, memory_order_release); }

bool
quasar_parse_integer(const char *text, int base, int *value)
{
   if (!text || !text[0] || !value || (base != 0 && base != 10 && base != 16))
      return false;
   errno = 0;
   char *tail;
   long parsed = strtol(text, &tail, base);
   if (errno || tail == text || *tail || parsed < INT_MIN || parsed > INT_MAX)
      return false;
   *value = (int)parsed;
   return true;
}

bool
quasar_parse_u32(const char *text, int base, uint32_t *value)
{
   if (!text || !value || (base != 0 && base != 10 && base != 16))
      return false;
   while (isspace((unsigned char)*text)) ++text;
   if (!*text || *text == '-')
      return false;
   errno = 0;
   char *tail;
   unsigned long long parsed = strtoull(text, &tail, base);
   if (errno || tail == text || *tail || parsed > UINT32_MAX)
      return false;
   *value = (uint32_t)parsed;
   return true;
}

uint32_t
quasar_cached_u32(const char *environment, int base, uint32_t fallback)
{
   uint32_t parsed;
   return quasar_parse_u32(quasar_cached_environment(environment), base, &parsed) ? parsed : fallback;
}

int
quasar_option_integer(const char *environment, const char *property, int base,
                       int fallback, const char **source)
{
   int value;
   const char *origin = "default";
   if (quasar_parse_integer(environment ? getenv(environment) : NULL, base, &value)) {
      origin = "env";
   } else {
      value = fallback;
#ifdef __ANDROID__
      char buffer[PROP_VALUE_MAX];
      int candidate;
      if (property && __system_property_get(property, buffer) > 0 &&
          quasar_parse_integer(buffer, base, &candidate)) {
         value = candidate;
         origin = "prop";
      }
#else
      (void)property;
#endif
   }
   if (source)
      *source = origin;
   return value;
}

struct option_entry {
   struct option_entry *next;
   const char *(*query)(const char *);
   const char *value;
   char name[];
};
static struct option_entry *option_entries;

const char *
quasar_cache_option(const char *name, const char *(*query)(const char *))
{
   if (!name || !query)
      return NULL;
   lock_options();
   for (struct option_entry *entry = option_entries; entry; entry = entry->next) {
      if (entry->query == query && strcmp(entry->name, name) == 0) {
         const char *result = entry->value;
         unlock_options();
         return result;
      }
   }
   const char *answer = query(name);
   size_t name_bytes = strlen(name) + 1;
   size_t value_bytes = answer ? strlen(answer) + 1 : 0;
   struct option_entry *entry = malloc(sizeof(*entry) + name_bytes + value_bytes);
   if (!entry) {
      unlock_options();
      return NULL;
   }
   entry->query = query;
   memcpy(entry->name, name, name_bytes);
   entry->value = answer ? entry->name + name_bytes : NULL;
   if (answer)
      memcpy(entry->name + name_bytes, answer, value_bytes);
   entry->next = option_entries;
   option_entries = entry;
   unlock_options();
   return entry->value;
}

static const char *read_environment(const char *name) { return getenv(name); }
const char *quasar_cached_environment(const char *name) { return quasar_cache_option(name, read_environment); }

static char cache_path[512];

struct integer_entry {
   struct integer_entry *next;
   const char *property;
   int base, fallback, value;
   char environment[];
};
static struct integer_entry *integer_entries;

int
quasar_cached_integer(const char *environment, const char *property, int base, int fallback)
{
   if (!environment)
      return fallback;
   if (!property)
      property = "";
   lock_options();
   for (struct integer_entry *entry = integer_entries; entry; entry = entry->next) {
      if (entry->base == base && entry->fallback == fallback &&
          !strcmp(entry->environment, environment) && !strcmp(entry->property, property)) {
         int value = entry->value;
         unlock_options();
         return value;
      }
   }
   int value = quasar_option_integer(environment, property[0] ? property : NULL, base, fallback, NULL);
   size_t names = strlen(environment) + 1;
   struct integer_entry *entry = malloc(sizeof(*entry) + names + strlen(property) + 1);
   if (entry) {
      memcpy(entry->environment, environment, names);
      entry->property = entry->environment + names;
      memcpy(entry->environment + names, property, strlen(property) + 1);
      entry->base = base;
      entry->fallback = fallback;
      entry->value = value;
      entry->next = integer_entries;
      integer_entries = entry;
   }
   unlock_options();
   return value;
}

void
quasar_cache_set_path(const char *path)
{
   lock_options();
   size_t length = path ? strlen(path) : 0;
   if (length && length < sizeof(cache_path))
      memcpy(cache_path, path, length + 1);
   else
      cache_path[0] = 0;
   unlock_options();
}

const char *
quasar_cache_path(void)
{
   static _Thread_local char snapshot[sizeof(cache_path)];
   lock_options();
   memcpy(snapshot, cache_path, sizeof(snapshot));
   unlock_options();
   return snapshot[0] ? snapshot : NULL;
}
