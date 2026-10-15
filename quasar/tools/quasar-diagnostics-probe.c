#include "quasar_diagnostics.h"
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <time.h>

static void *
measure(void *argument)
{
    uintptr_t id = (uintptr_t)argument;
    QUASAR_CPU_BEGIN();
    volatile uint64_t sum = id;
    for (unsigned n = 0; n < 100000; ++n) sum = sum * 1664525 + n;
    QUASAR_CPU_END(QUASAR_CPU_DECODE);
    quasar_profile_submit(id);
    quasar_profile_flush();
    return NULL;
}

int main(void)
{
    if (!quasar_profile_enabled() || !quasar_profile_cpu_enabled()) return 2;
    uint64_t wall_before = quasar_time_ns(), cpu_before = quasar_cpu_time_ns();
    struct timespec delay = {.tv_nsec = 30000000};
    if (nanosleep(&delay, NULL)) return 2;
    uint64_t cpu_after = quasar_cpu_time_ns(), wall_after = quasar_time_ns();
    if (wall_after < wall_before || cpu_after < cpu_before) return 1;
    uint64_t wall = wall_after - wall_before, cpu = cpu_after - cpu_before;
    if (wall < 10000000 || cpu >= wall * 9 / 10) return 1;
    pthread_t workers[64];
    for (uintptr_t id = 1; id <= 64; ++id)
        if (pthread_create(&workers[id - 1], NULL, measure, (void *)id)) return 1;
    for (unsigned n = 0; n < 64; ++n)
        if (pthread_join(workers[n], NULL)) return 1;
    printf("quasar_clock_probe=PASS sleep_wall_ns=%llu sleep_cpu_ns=%llu threads=64\n",
           (unsigned long long)wall, (unsigned long long)cpu);
    return 0;
}
