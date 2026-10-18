/*
 * RE Engine loose-file checks over Android FUSE storage. See vk_xclipse_reengine.h.
 *
 * Copyright 2026 Quasar
 * SPDX-License-Identifier: MIT
 */
#include "vk_xclipse_reengine.h"

#ifdef __ANDROID__

#include <ctype.h>
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <pthread.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <unistd.h>
#include <android/log.h>
#include <sys/stat.h>
#include <sys/statfs.h>
#include <sys/system_properties.h>

#define REENGINE_FUSE_SUPER_MAGIC 0x65735546u

static void
reengine_log(const char *fmt, ...) __attribute__((format(printf, 1, 2)));

static void
reengine_log(const char *fmt, ...)
{
   char buf[PATH_MAX + 128];
   va_list ap;
   va_start(ap, fmt);
   vsnprintf(buf, sizeof(buf), fmt, ap);
   va_end(ap);
   /* stderr lands in the launcher log next to the other "radv: Xclipse ..." lines. */
   fprintf(stderr, "radv: Xclipse RE Engine FUSE fix %s\n", buf);
   __android_log_print(ANDROID_LOG_INFO, "QUASAR_REENGINE", "%s", buf);
}

static bool
reengine_enabled(void)
{
   const char *e = getenv("QUASAR_REENGINE_FUSE_FIX");
   char v[PROP_VALUE_MAX] = {0};
   if (!(e && e[0]) && __system_property_get("debug.quasar_reengine_fuse_fix", v) > 0 && v[0])
      e = v;
   return !(e && e[0] == '0');
}

static bool
reengine_read_exe(char *arg0, size_t size)
{
   int fd = open("/proc/self/cmdline", O_RDONLY | O_CLOEXEC);
   if (fd < 0)
      return false;
   ssize_t n = read(fd, arg0, size - 1);
   close(fd);
   if (n <= 0 || !memchr(arg0, 0, n))
      return false;
   return true;
}

static void
reengine_app_defaults_once(void)
{
   char arg0[PATH_MAX];
   if (!reengine_read_exe(arg0, sizeof(arg0)))
      return;
   const char *name = arg0;
   for (const char *c = arg0; *c; c++) {
      if (*c == '/' || *c == '\\')
         name = c + 1;
   }
   if (strcasecmp(name, "re4.exe") == 0 && !getenv("MESA_GLSL_CACHE_MAX_SIZE"))
      setenv("MESA_SHADER_CACHE_MAX_SIZE", "2G", 0);
}

static pthread_once_t reengine_defaults_once = PTHREAD_ONCE_INIT;

void
vk_xclipse_reengine_app_defaults(void)
{
   pthread_once(&reengine_defaults_once, reengine_app_defaults_once);
}

static bool
reengine_exe_dir(char *out, size_t size)
{
   char arg0[PATH_MAX];
   if (!reengine_read_exe(arg0, sizeof(arg0)))
      return false;

   int len;
   if (isalpha((unsigned char)arg0[0]) && arg0[1] == ':' && arg0[2] == '\\') {
      const char *prefix = getenv("WINEPREFIX");
      if (!prefix || !prefix[0])
         return false;
      len = snprintf(out, size, "%s/dosdevices/%c:%s", prefix, tolower((unsigned char)arg0[0]), arg0 + 2);
   } else if (arg0[0] == '/') {
      len = snprintf(out, size, "%s", arg0);
   } else {
      return false;
   }
   if (len <= 0 || (size_t)len >= size)
      return false;
   for (char *c = out; *c; c++) {
      if (*c == '\\')
         *c = '/';
   }
   char *slash = strrchr(out, '/');
   if (!slash || slash == out)
      return false;
   *slash = 0;
   return true;
}

static bool
reengine_mkdir(const char *path)
{
   return mkdir(path, 0770) == 0 || errno == EEXIST;
}

static void
reengine_fuse_fix_once(void)
{
   if (!reengine_enabled())
      return;

   char dir[PATH_MAX], path[PATH_MAX + 32];
   if (!reengine_exe_dir(dir, sizeof(dir)))
      return;

   struct stat st;
   snprintf(path, sizeof(path), "%s/re_chunk_000.pak", dir);
   if (stat(path, &st) != 0)
      return; /* not an RE Engine game */

   struct statfs sfs;
   if (statfs(dir, &sfs) != 0 || (unsigned)sfs.f_type != REENGINE_FUSE_SUPER_MAGIC) {
      reengine_log("not needed: %s is not on FUSE storage", dir);
      return;
   }

   snprintf(path, sizeof(path), "%s/natives/STM/.ciopfs", dir);
   if (stat(path, &st) == 0) {
      reengine_log("marker present in %s", dir);
      return;
   }

   bool ok = true;
   snprintf(path, sizeof(path), "%s/natives", dir);
   ok = reengine_mkdir(path);
   if (ok) {
      snprintf(path, sizeof(path), "%s/natives/STM", dir);
      ok = reengine_mkdir(path);
   }
   if (ok) {
      snprintf(path, sizeof(path), "%s/natives/STM/.ciopfs", dir);
      int fd = open(path, O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC, 0660);
      ok = fd >= 0 || errno == EEXIST;
      if (fd >= 0)
         close(fd);
   }
   if (ok)
      reengine_log("created natives/STM/.ciopfs in %s (QUASAR_REENGINE_FUSE_FIX=0 disables)", dir);
   else
      reengine_log("could not create %s: %s", path, strerror(errno));
}

static pthread_once_t reengine_once = PTHREAD_ONCE_INIT;

void
vk_xclipse_reengine_fuse_fix(void)
{
   pthread_once(&reengine_once, reengine_fuse_fix_once);
}

#else /* !__ANDROID__ */

void
vk_xclipse_reengine_app_defaults(void)
{
}

void
vk_xclipse_reengine_fuse_fix(void)
{
}

#endif
