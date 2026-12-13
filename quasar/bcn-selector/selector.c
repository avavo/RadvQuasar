/* Android HAL selector for the Quasar AdrenoTools package. */
#define _GNU_SOURCE
#include <android/dlext.h>
#include <android/log.h>
#include <dlfcn.h>
#include <errno.h>
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/mman.h>
#include <sys/syscall.h>
#include <unistd.h>
#include "../include/quasar_bcn_selector_policy.h"

struct module;
struct device;
struct methods { int (*open)(const struct module *, const char *, struct device **); };
struct module {
   uint32_t tag;
   uint16_t version, hal_version;
   const char *id, *name, *author;
   struct methods *methods;
   void *dso;
   uint64_t reserved[25];
};

extern struct module HMI;

static int copy_region(int in, int out, off_t offset, uint64_t count)
{
   char buf[65536];
   while (count) {
      size_t n = count < sizeof(buf) ? (size_t)count : sizeof(buf);
      ssize_t got = pread(in, buf, n, offset);
      if (got <= 0) return -1;
      for (ssize_t pos = 0; pos < got;) {
         ssize_t written = write(out, buf + pos, got - pos);
         if (written <= 0) return -1;
         pos += written;
      }
      offset += got;
      count -= got;
   }
   return 0;
}

static int is_one(const char *name)
{
   const char *value = getenv(name);
   return value && strcmp(value, "1") == 0;
}

static int selector_open(const struct module *unused, const char *name, struct device **device)
{
   (void)unused;
   int legacy = quasar_bcn_selector_use_legacy(is_one);
   Dl_info info;
   struct stat st;
   char trailer[41] = {0}, procpath[512] = {0}, shimtrailer[33], cmdline[256] = {0};
   unsigned long long shim_size, driver_size;
   int source = -1, payload = -1, ret = -EINVAL;
   void *handle = NULL;
   if (!dladdr(&HMI, &info) || !info.dli_fname ||
       (source = open(info.dli_fname, O_RDONLY | O_CLOEXEC)) < 0 ||
       fstat(source, &st) || st.st_size < 40 ||
       pread(source, trailer, 40, st.st_size - 40) != 40 ||
       memcmp(trailer, "QSELECT:", 8) ||
       sscanf(trailer + 8, "%16llx%16llx", &shim_size, &driver_size) != 2 ||
       !shim_size || !driver_size || shim_size > (uint64_t)st.st_size - 40 ||
       driver_size > (uint64_t)st.st_size - 40 - shim_size)
      goto end;
   off_t shim_start = st.st_size - 40 - shim_size - driver_size;
   if (legacy) {
      payload = syscall(SYS_memfd_create, "quasar-vulkan", MFD_CLOEXEC);
   } else {
      /* The game process can be named wine64 or a Windows executable. Derive
       * the Android app's cache from the loaded HAL path when available. */
      const char *data = strstr(info.dli_fname, "/data/user/");
      const char *package = NULL;
      if (data) {
         package = strchr(data + strlen("/data/user/"), '/');
         if (package) package++;
      } else if ((data = strstr(info.dli_fname, "/data/data/"))) {
         package = data + strlen("/data/data/");
      }
      if (package) {
         const char *end = strchr(package, '/');
         if (end && end > package && (size_t)(end - package) < sizeof(cmdline)) {
            memcpy(cmdline, package, end - package);
            cmdline[end - package] = 0;
         }
      }
      int cmd = open("/proc/self/cmdline", O_RDONLY | O_CLOEXEC);
      if (cmd >= 0) {
         if (!*cmdline) (void)read(cmd, cmdline, sizeof(cmdline) - 1);
         close(cmd);
      }
      char *colon = strchr(cmdline, ':');
      if (colon) *colon = 0;
      if (strchr(cmdline, '/') || !strchr(cmdline, '.')) cmdline[0] = 0;
      if (*cmdline) snprintf(procpath, sizeof(procpath), "/data/user/%u/%s/cache/quasar-XXXXXX.so", (unsigned)getuid() / 100000, cmdline);
      else snprintf(procpath, sizeof(procpath), "/data/local/tmp/quasar-XXXXXX.so");
      payload = mkstemps(procpath, 3);
   }
   if (payload < 0 || copy_region(source, payload, shim_start + (legacy ? shim_size : 0),
                                   legacy ? driver_size : shim_size + driver_size))
      goto end;
   if (!legacy) {
      snprintf(shimtrailer, sizeof(shimtrailer), "BCNREAL:%024llu", shim_size);
      if (write(payload, shimtrailer, 32) != 32) goto end;
   }
   if (legacy) snprintf(procpath, sizeof(procpath), "/proc/self/fd/%d", payload);
   android_dlextinfo ext = { .flags = ANDROID_DLEXT_USE_LIBRARY_FD, .library_fd = payload };
   handle = android_dlopen_ext(procpath, RTLD_NOW | RTLD_LOCAL, &ext);
   if (!handle) {
      __android_log_print(ANDROID_LOG_ERROR, "QuasarSelector", "dlopen: %s", dlerror());
      goto end;
   }
   struct module *selected = dlsym(handle, "HMI");
   if (!selected || selected == &HMI || !selected->methods || !selected->methods->open)
      goto end;
   __android_log_print(ANDROID_LOG_INFO, "QuasarSelector", "mode=%s", legacy ? "legacy" : "bcnshim");
   ret = selected->methods->open(selected, name, device);
   /* Keep the selected DSO and its backing fd alive while its device is in use. */
   if (!ret) { payload = -1; handle = NULL; }
end:
   if (!legacy && *procpath) unlink(procpath);
   if (source >= 0) close(source);
   if (handle) dlclose(handle);
   if (payload >= 0) close(payload);
   return ret;
}

static struct methods selector_methods = { .open = selector_open };
__attribute__((visibility("default"))) struct module HMI = {
   .tag = 0x48574d54, .version = 1, .hal_version = 0,
   .id = "vulkan", .name = "Quasar BCn selector", .author = "Quasar",
   .methods = &selector_methods,
};
