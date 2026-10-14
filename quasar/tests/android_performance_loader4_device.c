/* Copyright 2026 Quasar. SPDX-License-Identifier: MIT */
#define _GNU_SOURCE
#define dlopen test_open
#define dlsym test_symbol
#define dlclose test_close
#define dlerror test_error
#define dladdr test_addr
#include "vk_android_performance_loader.h"
#undef dlopen
#undef dlsym
#undef dlclose
#undef dlerror
#undef dladdr
#include <assert.h>
#include <stdio.h>

enum { NORMAL, OTHER, FOREIGN, UNVERIFIED, PLATFORM_LOADED, SUCCESS,
       NO_PLATFORM, NO_SYMBOL, RETRY_FAIL, VALID_RETRY_FAIL };
static int scenario, android_calls, platform_opens, android_closes, platform_closes, existing_closes;
static int android_token, platform_token, existing_token, symbol_token;

void *test_open(const char *name, int flags)
{
   assert(!(flags & RTLD_GLOBAL));
   if (!strcmp(name, "libandroid.so")) {
      assert(flags & RTLD_NODELETE);
      ++android_calls;
      return scenario == NORMAL || ((scenario == SUCCESS || scenario == PLATFORM_LOADED) && android_calls == 2)
             ? &android_token : NULL;
   }
   if (!strcmp(name, "libcrypto.so")) {
      assert(flags & RTLD_NOLOAD);
      return scenario == FOREIGN || scenario == UNVERIFIED || scenario == PLATFORM_LOADED || scenario == VALID_RETRY_FAIL
             ? &existing_token : NULL;
   }
   assert(!strcmp(name, "/system/lib64/libcrypto.so") && (flags & RTLD_NODELETE));
   ++platform_opens;
   return scenario == NO_PLATFORM ? NULL : &platform_token;
}

void *test_symbol(void *handle, const char *name)
{
   assert(!strcmp(name, "OpenSSL_add_all_algorithms"));
   assert(handle == &platform_token || handle == &existing_token);
   return scenario == NO_SYMBOL || (handle == &existing_token && scenario == FOREIGN) ? NULL : &symbol_token;
}

int test_addr(const void *address, Dl_info *owner)
{
   assert(address == &symbol_token);
   owner->dli_fname = scenario == UNVERIFIED ? "/guest/libcrypto.so.3" : "/system/lib64/libcrypto.so";
   return 1;
}

char *test_error(void)
{
   return scenario == OTHER ? "unrelated missing dependency" :
      "cannot locate OpenSSL_add_all_algorithms referenced by libsqlite.so";
}

int test_close(void *handle)
{
   if (handle == &android_token) ++android_closes;
   else if (handle == &platform_token) ++platform_closes;
   else if (handle == &existing_token) ++existing_closes;
   else assert(0);
   return 0;
}

int main(void)
{
   for (scenario = NORMAL; scenario <= VALID_RETRY_FAIL; ++scenario) {
      android_calls = platform_opens = android_closes = platform_closes = existing_closes = 0;
      void *dependency = (void *)1;
      const char *reason = (void *)1;
      void *library = vk_android_performance_open_with_reason(&dependency, &reason);
      if (scenario == NORMAL) {
         assert(library == &android_token && !dependency && !reason && android_calls == 1 && !platform_opens);
      } else if (scenario == SUCCESS || scenario == PLATFORM_LOADED) {
         assert(library == &android_token && dependency == &platform_token && !reason && android_calls == 2 && platform_opens == 1);
         if (scenario == PLATFORM_LOADED) assert(existing_closes == 1);
      } else {
         assert(!library && !dependency && reason);
         if (scenario == OTHER) assert(android_calls == 1 && !platform_opens);
         if (scenario == FOREIGN || scenario == UNVERIFIED) assert(existing_closes == 1 && !platform_opens);
         if (scenario == NO_SYMBOL || scenario == RETRY_FAIL || scenario == VALID_RETRY_FAIL) assert(platform_closes == 1);
      }
      vk_android_performance_close(library, dependency);
      assert(android_closes == (library != NULL));
      if (scenario == SUCCESS || scenario == PLATFORM_LOADED) assert(platform_closes == 1);
   }
   puts("android_performance_loader4_test=PASS cases=10 foreign_rejected=yes global_symbol_injection=none");
   return 0;
}
