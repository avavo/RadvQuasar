/* Copyright 2026 Quasar. SPDX-License-Identifier: MIT */
#ifndef VK_ANDROID_PERFORMANCE_LOADER_H
#define VK_ANDROID_PERFORMANCE_LOADER_H
#include <dlfcn.h>
#include <string.h>

/* Preserve the public-library fast path. The narrowly scoped platform fallback
 * is Android-specific, and never replaces a foreign library or exports GLOBAL
 * symbols. NODELETE protects Android/Binder TLS destructors after teardown. */
static inline void *
vk_android_performance_open_with_reason(void **dependency, const char **reason)
{
   *dependency = NULL;
   if (reason) *reason = NULL;
   void *library = dlopen("libandroid.so", RTLD_NOW | RTLD_LOCAL | RTLD_NODELETE);
   if (library) return library;
   const char *error = dlerror();
   if (!error || !strstr(error, "OpenSSL_add_all_algorithms") || !strstr(error, "libsqlite.so")) {
      if (reason) *reason = "libandroid initial load failed outside the sqlite/OpenSSL fallback";
      return NULL;
   }
#ifdef __LP64__
   const char *path = "/system/lib64/libcrypto.so";
#else
   const char *path = "/system/lib/libcrypto.so";
#endif
   void *existing = dlopen("libcrypto.so", RTLD_NOW | RTLD_LOCAL | RTLD_NOLOAD);
   if (existing) {
      void *symbol = dlsym(existing, "OpenSSL_add_all_algorithms");
      Dl_info owner = {0};
      const int platform_owner = symbol && dladdr(symbol, &owner) && owner.dli_fname &&
                                 !strcmp(owner.dli_fname, path);
      dlclose(existing);
      if (!platform_owner) {
         if (reason) *reason = "libcrypto already loaded with an unverified platform ABI/owner";
         return NULL;
      }
      /* Reopen with NODELETE and an owned reference. A preloaded platform handle
       * is valid; only foreign or unverifiable ownership remains unavailable. */
   }
   void *platform = dlopen(path, RTLD_NOW | RTLD_LOCAL | RTLD_NODELETE);
   if (!platform) {
      if (reason) *reason = "platform crypto dependency could not be opened";
      return NULL;
   }
   if (!dlsym(platform, "OpenSSL_add_all_algorithms")) {
      dlclose(platform);
      if (reason) *reason = "platform crypto dependency lacks the required sqlite symbol";
      return NULL;
   }
   library = dlopen("libandroid.so", RTLD_NOW | RTLD_LOCAL | RTLD_NODELETE);
   if (!library) {
      dlclose(platform);
      if (reason) *reason = "libandroid retry failed after a verified LOCAL platform dependency";
      return NULL;
   }
   *dependency = platform;
   return library;
}

static inline void *
vk_android_performance_open(void **dependency)
{
   return vk_android_performance_open_with_reason(dependency, NULL);
}

static inline void
vk_android_performance_close(void *library, void *dependency)
{
   if (library) dlclose(library);
   if (dependency) dlclose(dependency);
}
#endif
