/* SPDX-License-Identifier: MIT */
#include "quasar_options.h"
#include <assert.h>
#include <limits.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>

static atomic_uint queries;
static const char *query(const char *name)
{
   atomic_fetch_add(&queries, 1);
   return name[0] == 'x' ? "value" : NULL;
}
static const char *alternate_query(const char *name)
{
   return name[0] == 'x' ? "alternate" : NULL;
}
static DWORD WINAPI worker(void *argument)
{
   (void)argument;
   char name[24];
   for (unsigned i = 0; i < 1000; ++i) {
      snprintf(name, sizeof(name), "%c%u", i & 1 ? 'x' : 'm', i);
      const char *value = quasar_cache_option(name, query);
      assert(i & 1 ? value && !strcmp(value, "value") : !value);
   }
   return 0;
}
int main(void)
{
   _putenv_s("QUASAR_MEMORY_LIMITS", "0");
   assert(!quasar_memory_limits_enabled());
   _putenv_s("QUASAR_MEMORY_LIMITS", "1");
   /* Options are cached for the lifetime of the process. */
   assert(!quasar_memory_limits_enabled());
   int parsed = 17;
   assert(quasar_parse_integer("-2147483648", 10, &parsed) && parsed == INT_MIN);
   assert(quasar_parse_integer("2147483647", 10, &parsed) && parsed == INT_MAX);
   assert(quasar_parse_integer("0x7fffffff", 0, &parsed) && parsed == INT_MAX);
   const char *invalid[] = {NULL, "", " ", "1x", "2147483648", "-2147483649", "99999999999999999999999", "0x", "--1"};
   for (unsigned i = 0; i < sizeof(invalid) / sizeof(invalid[0]); ++i) {
      parsed = 17;
      assert(!quasar_parse_integer(invalid[i], 10, &parsed) && parsed == 17);
   }
   uint32_t u32 = 17;
   assert(quasar_parse_u32("0xffffffff", 0, &u32) && u32 == UINT32_MAX);
   assert(quasar_parse_u32("4294967295", 10, &u32) && u32 == UINT32_MAX);
   const char *invalid_u32[] = {NULL, "", " ", "-1", " -1", "4294967296", "18446744073709551616", "1x"};
   for (unsigned i = 0; i < sizeof(invalid_u32) / sizeof(invalid_u32[0]); ++i) {
      u32 = 17;
      assert(!quasar_parse_u32(invalid_u32[i], 0, &u32) && u32 == 17);
   }
   _putenv_s("QUASAR_TEST_U32", "0xffffffff");
   assert(quasar_cached_u32("QUASAR_TEST_U32", 0, 0) == UINT32_MAX);
   _putenv_s("QUASAR_TEST_U32", "7");
   assert(quasar_cached_u32("QUASAR_TEST_U32", 0, 0) == UINT32_MAX);
   _putenv_s("QUASAR_TEST_INTEGER", "27");
   const char *source;
   assert(quasar_option_integer("QUASAR_TEST_INTEGER", NULL, 10, -1, &source) == 27);
   assert(!strcmp(source, "env"));
   _putenv_s("QUASAR_TEST_INTEGER", "bad");
   assert(quasar_option_integer("QUASAR_TEST_INTEGER", NULL, 10, -1, &source) == -1);
   assert(!strcmp(source, "default"));
   _putenv_s("QUASAR_TEST_CACHED_INTEGER", "4");
   assert(quasar_cached_integer("QUASAR_TEST_CACHED_INTEGER", NULL, 10, -1) == 4);
   _putenv_s("QUASAR_TEST_CACHED_INTEGER", "8");
   assert(quasar_cached_integer("QUASAR_TEST_CACHED_INTEGER", NULL, 10, -1) == 4);
   assert(quasar_cached_integer("QUASAR_TEST_CACHED_INTEGER", NULL, 16, -1) == 8);
   HANDLE threads[8];
   for (unsigned i = 0; i < 8; ++i) { threads[i] = CreateThread(NULL, 0, worker, NULL, 0, NULL); assert(threads[i]); }
   assert(WaitForMultipleObjects(8, threads, TRUE, INFINITE) == WAIT_OBJECT_0);
   for (unsigned i = 0; i < 8; ++i) CloseHandle(threads[i]);
   assert(atomic_load(&queries) == 1000);
   const char *collisions[] = {"xxxxxxxx-middle-A-suffix00", "xxxxxxxx-middle-B-suffix00", "xxxxxxxx-middle-C-suffix00"};
   for (unsigned i = 0; i < 3; ++i) {
      assert(!strcmp(quasar_cache_option(collisions[i], query), "value"));
      assert(!strcmp(quasar_cache_option(collisions[i], alternate_query), "alternate"));
   }
   for (unsigned i = 0; i < 3; ++i)
      assert(!strcmp(quasar_cache_option(collisions[i], query), "value"));
   assert(atomic_load(&queries) == 1003);
   _putenv_s("QUASAR_TEST_PROPERTY_KEY", "11");
   assert(quasar_cached_integer("QUASAR_TEST_PROPERTY_KEY", "property-a", 10, -1) == 11);
   _putenv_s("QUASAR_TEST_PROPERTY_KEY", "22");
   assert(quasar_cached_integer("QUASAR_TEST_PROPERTY_KEY", "property-b", 10, -1) == 22);
   assert(quasar_cached_integer("QUASAR_TEST_PROPERTY_KEY", "property-a", 10, -1) == 11);
   _putenv_s("QUASAR_TEST_PROPERTY_KEY", "33");
   assert(quasar_cached_integer("QUASAR_TEST_PROPERTY_KEY", "property-b", 10, -2) == 33);
   assert(quasar_cached_integer(NULL, NULL, 10, -7) == -7);
   assert(!quasar_cache_option(NULL, query) && !quasar_cache_option("x", NULL));
   quasar_cache_set_path("/data/user/0/test/cache");
   const char *snapshot = quasar_cache_path();
   assert(snapshot && !strcmp(snapshot, "/data/user/0/test/cache"));
   quasar_cache_set_path(NULL);
   assert(!quasar_cache_path());
   char long_path[513]; memset(long_path, 'x', 512); long_path[512] = 0;
   quasar_cache_set_path(long_path);
   assert(!quasar_cache_path());
   puts("PASS options concurrent_lookups=8000 distinct_cached=1003 queries=1003 negative_cache=PASS numeric_limits=PASS path_limits=PASS hash_collisions=PASS query_identity=PASS integer_key_identity=PASS");
   return 0;
}
