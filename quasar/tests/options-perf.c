/* SPDX-License-Identifier: MIT */
#define _GNU_SOURCE
#include "quasar_options.h"
#include <pthread.h>
#include <sched.h>
#include <stdatomic.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

const char *reference_quasar_cache_option(const char *, const char *(*)(const char *));
int reference_quasar_cached_integer(const char *, const char *, int, int);
static char names[256][64];
static atomic_uint ready, go, query_count;
static const char *query(const char *name)
{
    atomic_fetch_add_explicit(&query_count, 1, memory_order_relaxed);
    return name[strlen(name) - 1] == '0' ? NULL : "cached-value";
}
static uint64_t now_ns(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (uint64_t)t.tv_sec * 1000000000ull + t.tv_nsec;
}
struct worker {
    unsigned implementation, keys, iterations, core;
    uint64_t sum;
};
static void *run(void *data)
{
    struct worker *w = data;
    if (getenv("QUASAR_OPTION_PERF_PIN_THREADS")) {
        cpu_set_t cpus;
        CPU_ZERO(&cpus); CPU_SET(w->core, &cpus);
        if (sched_setaffinity(0, sizeof(cpus), &cpus)) abort();
    }
    atomic_fetch_add(&ready, 1);
    while (!atomic_load_explicit(&go, memory_order_acquire)) {}
    for (unsigned i = 0; i < w->iterations; ++i) {
        unsigned key = i % w->keys;
        const char *text = w->implementation ? quasar_cache_option(names[key], query) :
                                             reference_quasar_cache_option(names[key], query);
        int value = w->implementation ? quasar_cached_integer(names[key], NULL, 10, (int)key) :
                                       reference_quasar_cached_integer(names[key], NULL, 10, (int)key);
        w->sum += (uint64_t)value + (text ? strlen(text) : 0);
    }
    return NULL;
}
int main(void)
{
    setvbuf(stdout, NULL, _IONBF, 0);
    const char *setting = getenv("QUASAR_OPTION_PERF_POPULATED");
    unsigned populated = setting ? (unsigned)strtoul(setting, NULL, 10) : 256;
    if (populated < 4 || populated > 256) return 2;
    printf("option_context populated=%u pin_threads=%u\n", populated, getenv("QUASAR_OPTION_PERF_PIN_THREADS") != NULL);
    for (unsigned i = 0; i < populated; ++i) {
        snprintf(names[i], sizeof(names[i]), "QUASAR_OPTION_PERF_NEGATIVE_CACHED_KEY_%03u", i);
        quasar_cache_option(names[i], query);
        reference_quasar_cache_option(names[i], query);
        if (quasar_cached_integer(names[i], NULL, 10, (int)i) != (int)i ||
            reference_quasar_cached_integer(names[i], NULL, 10, (int)i) != (int)i) return 1;
    }
    for (unsigned threads = 1; threads <= 4; threads *= 4)
        for (unsigned keys = 4; keys <= 64 && keys <= populated; keys *= 16)
            for (unsigned rep = 0; rep < 4; ++rep) {
                uint64_t reference_sum = 0;
                for (unsigned order = 0; order < 2; ++order) {
                    unsigned implementation = (order + rep) & 1;
                    pthread_t ids[4];
                    struct worker workers[4] = {{0}};
                    atomic_store(&ready, 0); atomic_store(&go, 0);
                    for (unsigned t = 0; t < threads; ++t) {
                        workers[t] = (struct worker){implementation, keys, 500000, threads == 1 ? 9u : 6u + t, 0};
                        if (pthread_create(&ids[t], NULL, run, &workers[t])) return 1;
                    }
                    while (atomic_load(&ready) != threads) {}
                    uint64_t begin = now_ns();
                    atomic_store_explicit(&go, 1, memory_order_release);
                    uint64_t sum = 0;
                    for (unsigned t = 0; t < threads; ++t) {
                        if (pthread_join(ids[t], NULL)) return 1;
                        sum += workers[t].sum;
                    }
                    double ms = (now_ns() - begin) / 1e6;
                    if (!order) reference_sum = sum;
                    else if (sum != reference_sum) return 1;
                    printf("option_sample threads=%u keys=%u rep=%u implementation=%s calls=%u ms=%.6f sum=%llu\n",
                           threads, keys, rep, implementation ? "candidate" : "v034", threads * 1000000, ms,
                           (unsigned long long)sum);
                }
            }
    if (atomic_load(&query_count) != populated * 2) return 1;
    printf("option_perf=PASS queries=%u distinct_per_implementation=%u negative_cache=PASS sums_equal=1\n", populated * 2, populated);
    return 0;
}
