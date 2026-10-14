/* Copyright 2026 Quasar. SPDX-License-Identifier: MIT */
#ifndef VK_ANDROID_PERFORMANCE_LOADER_H
#define VK_ANDROID_PERFORMANCE_LOADER_H
#include <dlfcn.h>
#include <string.h>

/* Normally only the public NDK library is needed. Some Wine/Bionic environments
 * put OpenSSL 3's libcrypto.so symlink ahead of the Android dependency. Retry
 * only the observed sqlite/OpenSSL failure, with the platform dependency LOCAL.
 * Never change LD_LIBRARY_PATH, inject GLOBAL symbols, or replace a loaded lib.
 * NODELETE keeps Android/Binder TLS destructors mapped after device teardown.
 */
static inline void *
vk_android_performance_open(void **dependency)
{
   *dependency = NULL;
   void *library = dlopen("libandroid.so", RTLD_NOW | RTLD_LOCAL | RTLD_NODELETE);
   if (library)
      return library;
   const char *error = dlerror();
   if (!error || !strstr(error, "OpenSSL_add_all_algorithms") || !strstr(error, "libsqlite.so"))
      return NULL;

   /* A foreign library with the platform SONAME is already loaded: leave the
    * backend unavailable instead of mixing incompatible ABIs in that process. */
   void *existing = dlopen("libcrypto.so", RTLD_NOW | RTLD_LOCAL | RTLD_NOLOAD);
   if (existing) {
      dlclose(existing);
      return NULL;
   }
#ifdef __LP64__
   const char *path = "/system/lib64/libcrypto.so";
#else
   const char *path = "/system/lib/libcrypto.so";
#endif
   void *platform = dlopen(path, RTLD_NOW | RTLD_LOCAL | RTLD_NODELETE);
   if (!platform)
      return NULL;
   if (!dlsym(platform, "OpenSSL_add_all_algorithms")) {
      dlclose(platform);
      return NULL;
   }
   library = dlopen("libandroid.so", RTLD_NOW | RTLD_LOCAL | RTLD_NODELETE);
   if (!library) {
      dlclose(platform);
      return NULL;
   }
   *dependency = platform;
   return library;
}

static inline void
vk_android_performance_close(void *library, void *dependency)
{
   if (library)
      dlclose(library);
   if (dependency)
      dlclose(dependency);
}
#endif
