/*
 * Off-CPU sampler for a Winlator game process: records, for every thread, the scheduler state,
 * CPU, cumulative run time and run-queue delay (schedstat), the kernel wait channel and the
 * blocked syscall, every `interval_us`. Run with run-as from the app's private storage so the
 * game's /proc entries are readable. Output is one text line per thread per sample:
 *   t_ns tid state cpu run_ns delay_ns wchan syscall_nr arg0 arg2 comm
 * plus "#" header lines. Post-process on the host (analyze-thread-states.py).
 *
 * Build: <ndk>/clang --target=aarch64-linux-android33 -O2 -Wall -Wextra -Werror \
 *        -o winlator-thread-state-sampler winlator-thread-state-sampler.c
 * Usage: winlator-thread-state-sampler <pid> <seconds> <interval_us> <out>
 */
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

static uint64_t
now_ns(void)
{
   struct timespec ts;
   clock_gettime(CLOCK_BOOTTIME, &ts);
   return (uint64_t)ts.tv_sec * 1000000000ull + (uint64_t)ts.tv_nsec;
}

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
   if (argc != 5) {
      fprintf(stderr, "usage: %s <pid> <seconds> <interval_us> <out>\n", argv[0]);
      return 2;
   }
   const int pid = atoi(argv[1]);
   const double seconds = atof(argv[2]);
   const long interval_us = atol(argv[3]);
   FILE *out = fopen(argv[4], "we");
   if (pid <= 0 || seconds <= 0 || interval_us < 500 || !out) {
      fprintf(stderr, "bad arguments or cannot open output: %s\n", strerror(errno));
      return 2;
   }
   static char obuf[1 << 20];
   setvbuf(out, obuf, _IOFBF, sizeof(obuf));

   char path[128], buf[1024], wchan[64], sys[256];
   const uint64_t start = now_ns();
   const uint64_t end = start + (uint64_t)(seconds * 1e9);
   fprintf(out, "# pid %d interval_us %ld start_ns %llu\n", pid, interval_us, (unsigned long long)start);
   unsigned long samples = 0;

   for (uint64_t next = start; next < end; next += (uint64_t)interval_us * 1000ull) {
      uint64_t t = now_ns();
      if (t < next) {
         struct timespec d = {.tv_sec = 0, .tv_nsec = (long)(next - t)};
         nanosleep(&d, NULL);
      }
      t = now_ns();
      snprintf(path, sizeof(path), "/proc/%d/task", pid);
      DIR *dir = opendir(path);
      if (!dir)
         break; /* process exited */
      struct dirent *de;
      while ((de = readdir(dir))) {
         if (de->d_name[0] < '0' || de->d_name[0] > '9')
            continue;
         const char *tid = de->d_name;

         snprintf(path, sizeof(path), "/proc/%d/task/%s/stat", pid, tid);
         if (read_small(path, buf, sizeof(buf)) <= 0)
            continue;
         char *lp = strchr(buf, '('), *rp = strrchr(buf, ')');
         if (!lp || !rp)
            continue;
         char comm[32];
         size_t clen = (size_t)(rp - lp - 1);
         if (clen >= sizeof(comm))
            clen = sizeof(comm) - 1;
         memcpy(comm, lp + 1, clen);
         comm[clen] = 0;
         for (char *c = comm; *c; c++)
            if (*c == ' ' || *c == '\t')
               *c = '_';
         /* After ')': token 0 = state (field 3), token 36 = processor (field 39). */
         char state = '?';
         long cpu = -1;
         char *p = rp + 1;
         for (int tok = 0; tok <= 36 && *p; tok++) {
            while (*p == ' ')
               p++;
            if (tok == 0)
               state = *p;
            else if (tok == 36)
               cpu = strtol(p, NULL, 10);
            while (*p && *p != ' ')
               p++;
         }

         unsigned long long run_ns = 0, delay_ns = 0;
         snprintf(path, sizeof(path), "/proc/%d/task/%s/schedstat", pid, tid);
         if (read_small(path, buf, sizeof(buf)) > 0)
            sscanf(buf, "%llu %llu", &run_ns, &delay_ns);

         strcpy(wchan, "-");
         if (state != 'R') {
            snprintf(path, sizeof(path), "/proc/%d/task/%s/wchan", pid, tid);
            if (read_small(path, wchan, sizeof(wchan)) <= 0 || !wchan[0])
               strcpy(wchan, "-");
         }

         long nr = -2;
         unsigned long long a0 = 0, a1 = 0, a2 = 0;
         if (state != 'R') {
            snprintf(path, sizeof(path), "/proc/%d/task/%s/syscall", pid, tid);
            if (read_small(path, sys, sizeof(sys)) > 0) {
               if (!strncmp(sys, "running", 7))
                  nr = -1;
               else
                  sscanf(sys, "%ld %llx %llx %llx", &nr, &a0, &a1, &a2);
            }
         }
         fprintf(out, "%llu %s %c %ld %llu %llu %s %ld %llx %llx %s\n", (unsigned long long)t, tid,
                 state, cpu, run_ns, delay_ns, wchan, nr, a0, a2, comm);
      }
      closedir(dir);
      samples++;
   }
   fprintf(out, "# samples %lu end_ns %llu\n", samples, (unsigned long long)now_ns());
   fclose(out);
   printf("SAMPLER_DONE samples=%lu\n", samples);
   return 0;
}
