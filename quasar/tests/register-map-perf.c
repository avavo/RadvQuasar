/* SPDX-License-Identifier: MIT */
#include "quasar_register_map.h"
#include "fixtures/register-map-v033.h"
#include <inttypes.h>
#include <stdio.h>
#include <time.h>

static uint64_t now_ns(void)
{
    struct timespec t;
    timespec_get(&t, TIME_UTC);
    return (uint64_t)t.tv_sec * 1000000000ull + t.tv_nsec;
}

static volatile uint32_t inputs[1024];
static volatile uint64_t sink;

__attribute__((noinline)) static uint64_t bench_reference(unsigned rounds)
{
    uint64_t sum = 0;
    for (unsigned r = 0; r < rounds; ++r)
        for (unsigned i = 0; i < 1024; ++i)
            sum += quasar_reference_register_translate(i & 7 ? 0 : 1, inputs[i]);
    return sum;
}

__attribute__((noinline)) static uint64_t bench_direct(unsigned rounds)
{
    uint64_t sum = 0;
    for (unsigned r = 0; r < rounds; ++r)
        for (unsigned i = 0; i < 1024; ++i)
            sum += quasar_register_translate(i & 7 ? 0 : 1, inputs[i]);
    return sum;
}

int main(void)
{
    uint64_t checked = 0;
    for (unsigned space = 0; space < 5; ++space)
        for (uint32_t address = 0; address < 0x10000; ++address) {
            uint32_t expected = quasar_reference_register_translate(space, address);
            uint32_t actual = quasar_register_translate(space, address);
            if (expected != actual) {
                printf("FAIL space=%u address=%x expected=%x actual=%x\n", space, address, expected, actual);
                return 1;
            }
            ++checked;
        }
    uint32_t state = 0xa7134e5b;
    for (unsigned i = 0; i < 1024; ++i) {
        state = state * 1664525u + 1013904223u;
        inputs[i] = state >> 22;
        for (unsigned space = 0; space < 5; ++space) {
            if (quasar_register_translate(space, state) != quasar_reference_register_translate(space, state))
                return 1;
            ++checked;
        }
    }
    sink = bench_reference(100);
    sink = bench_direct(100);
    for (unsigned rep = 0; rep < 8; ++rep) {
        unsigned first = rep & 1;
        uint64_t sums[2] = {0};
        for (unsigned step = 0; step < 2; ++step) {
            unsigned direct = first ^ step;
            uint64_t start = now_ns();
            sums[direct] = direct ? bench_direct(10000) : bench_reference(10000);
            uint64_t duration = now_ns() - start;
            sink = sums[direct];
            printf("register_bench direct=%u rep=%u calls=10240000 ns=%" PRIu64 " checksum=%" PRIu64 "\n",
                   direct, rep, duration, sums[direct]);
        }
        if (sums[0] != sums[1]) return 1;
    }
    printf("register_map=PASS addresses_checked=%" PRIu64 "\n", checked);
    return 0;
}
