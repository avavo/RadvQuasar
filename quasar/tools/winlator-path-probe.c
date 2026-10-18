/*
 * Samples the path arguments of a game's blocked filesystem syscalls (openat, newfstatat,
 * faccessat, statx, getdents64 via its fd) to see which files Wine keeps looking up.
 * Run with run-as next to the game (same uid, debuggable app).
 *
 * Usage: winlator-path-probe <pid> <seconds> <interval_us>
 * Prints "count syscall path" lines sorted by the caller.
 */
#include <dirent.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

static ssize_t
read_small(const char *path, char *buf, size_t size)
{
   int fd = open(path, O_RDONLY | O_CLOEXEC);
   if (fd < 0)
      return -1;
   ssize_t n = read(fd, buf, size - 1);
   close(fd);
   if (n < 0)
      return -1;
   buf[n] = 0;
   return n;
}

int
main(int argc, char **argv)
{
   if (argc != 4) {
      fprintf(stderr, "usage: %s <pid> <seconds> <interval_us>\n", argv[0]);
      return 2;
   }
   const int pid = atoi(argv[1]);
   const double seconds = atof(argv[2]);
   const long interval_us = atol(argv[3]);
   char path[128], sys[256], name[512];
   snprintf(path, sizeof(path), "/proc/%d/mem", pid);
   int mem = open(path, O_RDONLY | O_CLOEXEC);
   if (mem < 0) {
      perror("open mem");
      return 1;
   }
   struct timespec ts;
   clock_gettime(CLOCK_MONOTONIC, &ts);
   const double end = ts.tv_sec + ts.tv_nsec / 1e9 + seconds;
   for (;;) {
      clock_gettime(CLOCK_MONOTONIC, &ts);
      if (ts.tv_sec + ts.tv_nsec / 1e9 > end)
         break;
      snprintf(path, sizeof(path), "/proc/%d/task", pid);
      DIR *dir = opendir(path);
      if (!dir)
         break;
      struct dirent *de;
      while ((de = readdir(dir))) {
         if (de->d_name[0] < '0' || de->d_name[0] > '9')
            continue;
         snprintf(path, sizeof(path), "/proc/%d/task/%s/syscall", pid, de->d_name);
         if (read_small(path, sys, sizeof(sys)) <= 0 || !strncmp(sys, "running", 7))
            continue;
         long nr = -1;
         unsigned long long a0 = 0, a1 = 0;
         if (sscanf(sys, "%ld %llx %llx", &nr, &a0, &a1) != 3)
            continue;
         /* 56 openat, 79 newfstatat, 48 faccessat, 291 statx, 439 faccessat2: path in arg1.
          * 61 getdents64: fd in arg0. */
         if (nr == 56 || nr == 79 || nr == 48 || nr == 291 || nr == 439) {
            /* Android heap pointers carry a top-byte tag (TBI); /proc/pid/mem wants the plain address. */
            ssize_t n = pread(mem, name, sizeof(name) - 1, (off_t)(a1 & 0x00ffffffffffffffull));
            if (n <= 0)
               continue;
            name[n] = 0;
            printf("%s %ld %s\n", de->d_name, nr, name);
         } else if (nr == 61) {
            char link[64];
            snprintf(link, sizeof(link), "/proc/%d/fd/%llu", pid, a0);
            ssize_t n = readlink(link, name, sizeof(name) - 1);
            if (n <= 0)
               continue;
            name[n] = 0;
            printf("%s 61 %s\n", de->d_name, name);
         }
      }
      closedir(dir);
      usleep((useconds_t)interval_us);
   }
   return 0;
}
