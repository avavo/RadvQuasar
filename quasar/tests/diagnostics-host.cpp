#include "quasar_diagnostics.h"
#include <atomic>
#include <cstdlib>
#include <cstdio>
#include <cstring>
#include <limits>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#undef assert
#define assert(condition) do { \
    if (!(condition)) { \
        std::fprintf(stderr, "CHECK failed at line %d: %s\n", __LINE__, #condition); \
        std::abort(); \
    } \
} while (0)

struct message { int thread; int priority; std::string tag, text; };
static std::mutex output_mutex;
static std::vector<message> output;
static std::atomic<int> primary_property{-1}, legacy_property{0};
static std::atomic<int> legacy_profile_property{-1}, legacy_window_property{-1};
static std::atomic<unsigned> clock_reads{0};
static thread_local int worker;
static thread_local uint64_t wall = 10000000, cpu = 1000000;

extern "C" uint64_t quasar_test_clock(bool is_cpu)
{
    clock_reads.fetch_add(1);
    return is_cpu ? cpu : wall;
}

extern "C" int quasar_test_property(const char *name, char *value)
{
    int result = -1;
    if (!strcmp(name, "debug.quasar.log")) result = primary_property.load();
    if (!strcmp(name, "debug.radv_xclipse_log")) result = legacy_property.load();
    if (!strcmp(name, "debug.radv_xclipse_perf")) result = legacy_profile_property.load();
    if (!strcmp(name, "debug.radv_xclipse_perf_ms")) result = legacy_window_property.load();
    if (result < 0) { value[0] = 0; return 0; }
    return std::snprintf(value, 128, "%d", result);
}

extern "C" void quasar_test_emit(int priority, const char *tag, const char *text)
{
    std::lock_guard<std::mutex> lock(output_mutex);
    output.push_back({worker, priority, tag, text});
}

static bool has(const message &entry, const std::string &token)
{
    return entry.text.find(token) != std::string::npos;
}

int main(int argc, char **argv)
{
    assert(argc == 2);
    std::string mode = argv[1];
    if (mode == "disabled") {
        primary_property = 2;
        assert(quasar_diag_level() == 0);
        int evaluated = 0;
        QUASAR_DIAG(4, "test", "%d", ++evaluated);
        QUASAR_TRACE("%d", ++evaluated);
        assert(evaluated == 0 && output.empty());
        { QUASAR_CPU_BEGIN(); cpu += 1000; QUASAR_CPU_END(QUASAR_CPU_DECODE); }
        quasar_profile_submit(100); quasar_profile_wait(200);
        quasar_profile_pipeline(300, 1, 0); quasar_profile_present();
        quasar_profile_cpu_add(QUASAR_CPU_DECODE, 400); quasar_profile_flush();
        assert(clock_reads == 0 && output.empty());
        QUASAR_DIAG(6, "critical", "%d", ++evaluated);
        assert(evaluated == 1 && output.size() == 1 && output[0].priority == 6);
    } else if (mode == "enabled") {
        assert(quasar_diag_level() == 1 && quasar_profile_enabled() && quasar_profile_cpu_enabled());
        { QUASAR_CPU_BEGIN(); cpu += 123; wall += 5000000; QUASAR_CPU_END(QUASAR_CPU_DECODE); }
        quasar_profile_submit(12); quasar_profile_wait(34);
        quasar_profile_pipeline(56, 3, 2); quasar_profile_present();
        quasar_profile_cpu_add(QUASAR_CPU_COMPILE, 7);
        quasar_profile_cpu_add(static_cast<quasar_cpu_scope>(-1), 10000);
        quasar_profile_flush();
        assert(output.size() == 1);
        for (const char *token : {"cpu_decode_ns=123 ", "cpu_compile_ns=7 ", "submit_ns=12 submits=1 ",
             "wait_ns=34 waits=1 ", "pipeline_ns=56 pipelines=3 ", "geometry_pipelines=2 present_markers=1 ",
             "cpu_calls=1,0,0,1"}) assert(has(output[0], token));
        unsigned reads = clock_reads;
        quasar_profile_flush();
        assert(output.size() == 1 && clock_reads == reads);
        quasar_profile_submit(std::numeric_limits<uint64_t>::max());
        quasar_profile_submit(5); quasar_profile_flush();
        assert(has(output.back(), "submit_ns=18446744073709551615 submits=2 "));
        quasar_diag_write(4, nullptr, "%s", std::string(3000, 'x').c_str());
        assert(output.back().text.size() == 1023 && output.back().tag == "QUASAR");
    } else if (mode == "concurrency") {
        std::vector<std::thread> threads;
        for (int id = 1; id <= 64; ++id) threads.emplace_back([id] {
            worker = id;
            for (unsigned n = 0; n < 1000; ++n) {
                quasar_profile_submit(id);
                quasar_profile_cpu_add(QUASAR_CPU_SUBMIT, 2 * id);
            }
            quasar_profile_pipeline(3, 2, 1);
            quasar_profile_flush();
        });
        for (auto &thread : threads) thread.join();
        assert(output.size() == 64);
        bool seen[65] = {};
        for (const auto &entry : output) {
            assert(entry.thread >= 1 && entry.thread <= 64 && !seen[entry.thread]);
            seen[entry.thread] = true;
            assert(has(entry, "submit_ns=" + std::to_string(entry.thread * 1000) + " submits=1000 "));
            assert(has(entry, "cpu_submit_ns=" + std::to_string(entry.thread * 2000) + " "));
            assert(has(entry, "cpu_calls=0,1000,0,0"));
        }
    } else if (mode == "properties") {
        primary_property = 1;
        assert(quasar_diag_level() == 1);
        primary_property = 0; legacy_property = 2;
        for (unsigned n = 0; n < 4096; ++n) quasar_diag_level();
        assert(quasar_diag_level() == 0);
        primary_property = -1;
        for (unsigned n = 0; n < 4096; ++n) quasar_diag_level();
        assert(quasar_diag_level() == 2);
    } else if (mode == "properties-profile") {
        legacy_profile_property = 1;
        legacy_window_property = 1;
        assert(quasar_profile_enabled());
        quasar_profile_submit(10);
        wall += 2000000;
        quasar_profile_submit(20);
        assert(output.size() == 1 && has(output[0], "submit_ns=30 submits=2 "));
    } else if (mode == "window") {
        quasar_profile_submit(10);
        wall += 2000000;
        quasar_profile_submit(20);
        assert(output.size() == 1 && has(output[0], "wall_ns=2000000 submit_ns=30 submits=2 "));
        quasar_profile_submit(30); quasar_profile_flush();
        assert(output.size() == 2 && has(output[1], "submit_ns=30 submits=1 "));
    } else if (mode == "cpu-only") {
        assert(quasar_diag_level() == 0 && !quasar_profile_enabled() && quasar_profile_cpu_enabled());
        quasar_profile_cpu_add(QUASAR_CPU_COMPILE, 50);
        quasar_profile_submit(900); quasar_profile_flush();
        assert(output.size() == 1 && has(output[0], "cpu_compile_ns=50 ") && has(output[0], "submits=0 "));
    } else {
        assert(false);
    }
    std::printf("quasar_diagnostics_test=PASS case=%s\n", mode.c_str());
}
