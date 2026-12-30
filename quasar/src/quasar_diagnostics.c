/* SPDX-License-Identifier: MIT */
#include "quasar_diagnostics.h"

#include <inttypes.h>
#include <stdarg.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#ifdef __ANDROID__
#include <sys/system_properties.h>
#endif

void
quasar_diag_build(void)
{
#if defined(RADV_XCLIPSE_BUILD)
    const char *identity = RADV_XCLIPSE_BUILD;
#elif defined(PACKAGE_VERSION)
    const char *identity = "Mesa " PACKAGE_VERSION;
#else
    const char *identity = "Mesa";
#endif
#if defined(ANDROID_API_LEVEL)
    const int api = ANDROID_API_LEVEL;
#else
    const int api = 0;
#endif
    QUASAR_DIAG(4, "RADV_BUILD", "[BUILD] %s api=%d", identity, api);
}

void
quasar_profile_frame(bool performance_hint, void (*hint)(void))
{
    quasar_profile_present();
    if (performance_hint && hint) hint();
}

#ifdef QUASAR_DIAGNOSTICS_TEST
uint64_t quasar_test_clock(bool cpu);
int quasar_test_property(const char *name, char *value);
void quasar_test_emit(int priority, const char *tag, const char *message);
#endif

struct quasar_diag_config {
    int log_override;
    bool profile;
    bool cpu;
    uint64_t window_ns;
};

struct quasar_thread_samples {
    uint64_t started;
    uint64_t submit_ns, wait_ns, pipeline_ns, compute_pipeline_ns, compile_wait_ns, aco_ns;
    uint64_t submits, waits, pipelines, compute_pipelines, geometry_pipelines, present_markers;
    uint64_t compile_waits, compile_jobs_limit, compile_jobs_peak, aco_calls;
    uint64_t cpu_ns[QUASAR_CPU_SCOPE_COUNT];
    uint64_t cpu_calls[QUASAR_CPU_SCOPE_COUNT];
};

static struct quasar_diag_config config;
static atomic_int config_state;
static _Thread_local struct quasar_thread_samples samples;
static _Thread_local unsigned property_poll;
static _Thread_local int property_level;

static int
read_property(const char *name, char *value)
{
    value[0] = 0;
#ifdef QUASAR_DIAGNOSTICS_TEST
    return quasar_test_property(name, value);
#elif defined(__ANDROID__)
    return __system_property_get(name, value);
#else
    (void)name;
    return 0;
#endif
}

static const char *
setting(const char *primary, const char *compatibility)
{
    const char *value = getenv(primary);
    return value && value[0] ? value : getenv(compatibility);
}

static long
number(const char *value, long fallback, long minimum, long maximum)
{
    if (!value || !value[0])
        return fallback;
    char *end;
    long result = strtol(value, &end, 10);
    return *end || result < minimum || result > maximum ? fallback : result;
}

static int
log_property(void)
{
    char value[128];
    if (!read_property("debug.quasar.log", value))
        read_property("debug.radv_xclipse_log", value);
    return (int)number(value, 0, 0, 2);
}

static void
configure(void)
{
    if (atomic_load_explicit(&config_state, memory_order_acquire) == 2)
        return;
    int expected = 0;
    if (atomic_compare_exchange_strong_explicit(&config_state, &expected, 1,
                                               memory_order_acq_rel, memory_order_acquire)) {
        const char *level = setting("QUASAR_LOG", "RADV_XCLIPSE_LOG");
        config.log_override = level && level[0] ? (int)number(level, 0, 0, 2) : -1;
        const char *profile = setting("QUASAR_PROFILE", "RADV_XCLIPSE_PERF");
        char property[128];
        if (!profile || !profile[0]) {
            if (!read_property("debug.quasar.profile", property))
                read_property("debug.radv_xclipse_perf", property);
            profile = property;
        }
        config.profile = number(profile, 0, 0, 1) == 1;
        config.cpu = number(setting("QUASAR_PROFILE_CPU", "RADV_XCLIPSE_CPU_PROFILE"), 0, 0, 1) == 1;
        const char *window = setting("QUASAR_PROFILE_MS", "RADV_XCLIPSE_PERF_MS");
        char window_property[128];
        if (!window || !window[0]) {
            if (!read_property("debug.quasar.profile_ms", window_property))
                read_property("debug.radv_xclipse_perf_ms", window_property);
            window = window_property;
        }
        config.window_ns = (uint64_t)number(window, 2000, 1, 60000) * 1000000;
        atomic_store_explicit(&config_state, 2, memory_order_release);
    } else {
        while (atomic_load_explicit(&config_state, memory_order_acquire) != 2) {}
    }
}

int
quasar_diag_level(void)
{
    configure();
    if (config.log_override >= 0)
        return config.log_override;
    if ((property_poll++ & 4095u) == 0)
        property_level = log_property();
    return property_level;
}

void
quasar_diag_write(int priority, const char *tag, const char *format, ...)
{
    if (!format)
        return;
    char message[1024];
    va_list args;
    va_start(args, format);
    int length = vsnprintf(message, sizeof(message), format, args);
    va_end(args);
    if (length < 0)
        return;
    tag = tag ? tag : "QUASAR";
#ifdef QUASAR_DIAGNOSTICS_TEST
    quasar_test_emit(priority, tag, message);
#elif defined(__ANDROID__)
    __android_log_write(priority, tag, message);
#else
    (void)priority;
    fprintf(stderr, "%s: %s\n", tag, message);
#endif
}

bool
quasar_profile_enabled(void)
{
    configure();
    return config.profile;
}

bool
quasar_profile_cpu_enabled(void)
{
    configure();
    return config.cpu;
}

static uint64_t
clock_ns(bool cpu)
{
#ifdef QUASAR_DIAGNOSTICS_TEST
    return quasar_test_clock(cpu);
#else
    struct timespec now;
    if (clock_gettime(cpu ? CLOCK_THREAD_CPUTIME_ID : CLOCK_MONOTONIC, &now))
        return 0;
    return (uint64_t)now.tv_sec * 1000000000 + (uint64_t)now.tv_nsec;
#endif
}

uint64_t quasar_time_ns(void) { return clock_ns(false); }
uint64_t quasar_cpu_time_ns(void) { return clock_ns(true); }

static void
add(uint64_t *total, uint64_t value)
{
    *total = UINT64_MAX - *total < value ? UINT64_MAX : *total + value;
}

static void
report(uint64_t now)
{
    struct quasar_thread_samples done = samples;
    memset(&samples, 0, sizeof(samples));
    uint64_t elapsed = now >= done.started ? now - done.started : 0;
    quasar_diag_write(4, "QUASAR_PROFILE",
        "[QPROFILE] scope=thread wall_ns=%" PRIu64 " submit_ns=%" PRIu64 " submits=%" PRIu64
        " wait_ns=%" PRIu64 " waits=%" PRIu64 " pipeline_ns=%" PRIu64 " pipelines=%" PRIu64
        " compute_pipeline_ns=%" PRIu64 " compute_pipelines=%" PRIu64
        " compile_wait_ns=%" PRIu64 " compile_waits=%" PRIu64
        " compile_jobs_limit=%" PRIu64 " compile_jobs_peak=%" PRIu64
        " aco_ns=%" PRIu64 " aco_calls=%" PRIu64
        " geometry_pipelines=%" PRIu64 " present_markers=%" PRIu64
        " cpu_decode_ns=%" PRIu64 " cpu_submit_ns=%" PRIu64 " cpu_pipeline_ns=%" PRIu64
        " cpu_compile_ns=%" PRIu64 " cpu_aco_ns=%" PRIu64 " cpu_aco_calls=%" PRIu64
        " cpu_calls=%" PRIu64 ",%" PRIu64 ",%" PRIu64 ",%" PRIu64,
        elapsed, done.submit_ns, done.submits, done.wait_ns, done.waits, done.pipeline_ns, done.pipelines,
        done.compute_pipeline_ns, done.compute_pipelines, done.compile_wait_ns, done.compile_waits,
        done.compile_jobs_limit, done.compile_jobs_peak, done.aco_ns, done.aco_calls,
        done.geometry_pipelines, done.present_markers,
        done.cpu_ns[0], done.cpu_ns[1], done.cpu_ns[2], done.cpu_ns[3], done.cpu_ns[4], done.cpu_calls[4],
        done.cpu_calls[0], done.cpu_calls[1], done.cpu_calls[2], done.cpu_calls[3]);
}

static void
tick(void)
{
    uint64_t now = quasar_time_ns();
    if (!samples.started) {
        samples.started = now ? now : 1;
    } else if (now < samples.started || now - samples.started >= config.window_ns) {
        report(now);
    }
}

void
quasar_profile_submit(uint64_t wall_ns)
{
    if (!quasar_profile_enabled()) return;
    add(&samples.submit_ns, wall_ns);
    add(&samples.submits, 1);
    tick();
}

void
quasar_profile_wait(uint64_t wall_ns)
{
    if (!quasar_profile_enabled()) return;
    add(&samples.wait_ns, wall_ns);
    add(&samples.waits, 1);
    tick();
}

void
quasar_profile_pipeline(uint64_t wall_ns, uint32_t pipelines, uint32_t geometry_pipelines)
{
    quasar_profile_pipeline_timed(wall_ns, 0, pipelines, geometry_pipelines);
}

void
quasar_profile_pipeline_timed(uint64_t wall_ns, uint64_t cpu_ns, uint32_t pipelines,
                              uint32_t geometry_pipelines)
{
    const bool profile = quasar_profile_enabled();
    const bool profile_cpu = quasar_profile_cpu_enabled();
    if (!profile && !profile_cpu) return;
    if (profile) {
        add(&samples.pipeline_ns, wall_ns);
        add(&samples.pipelines, pipelines);
        add(&samples.geometry_pipelines, geometry_pipelines);
    }
    if (profile_cpu && cpu_ns) {
        add(&samples.cpu_ns[QUASAR_CPU_PIPELINE], cpu_ns);
        add(&samples.cpu_calls[QUASAR_CPU_PIPELINE], 1);
    }
    tick();
}

void
quasar_profile_compute_pipeline(uint64_t wall_ns, uint64_t cpu_ns, uint32_t pipelines)
{
    const bool profile = quasar_profile_enabled();
    const bool profile_cpu = quasar_profile_cpu_enabled();
    if (!profile && !profile_cpu) return;
    if (profile) {
        add(&samples.compute_pipeline_ns, wall_ns);
        add(&samples.compute_pipelines, pipelines);
    }
    if (profile_cpu && cpu_ns) {
        add(&samples.cpu_ns[QUASAR_CPU_PIPELINE], cpu_ns);
        add(&samples.cpu_calls[QUASAR_CPU_PIPELINE], 1);
    }
    tick();
}

void
quasar_profile_compile_gate(uint64_t wait_ns, bool waited, uint32_t limit, uint32_t peak)
{
    if (!quasar_profile_enabled()) return;
    add(&samples.compile_wait_ns, wait_ns);
    if (waited)
        add(&samples.compile_waits, 1);
    if (samples.compile_jobs_limit < limit)
        samples.compile_jobs_limit = limit;
    if (samples.compile_jobs_peak < peak)
        samples.compile_jobs_peak = peak;
    tick();
}

void
quasar_profile_aco(uint64_t wall_ns, uint64_t cpu_ns)
{
    const bool profile = quasar_profile_enabled();
    const bool profile_cpu = quasar_profile_cpu_enabled();
    if (!profile && !profile_cpu) return;
    if (profile && wall_ns) {
        add(&samples.aco_ns, wall_ns);
        add(&samples.aco_calls, 1);
    }
    if (profile_cpu && cpu_ns) {
        add(&samples.cpu_ns[QUASAR_CPU_ACO], cpu_ns);
        add(&samples.cpu_calls[QUASAR_CPU_ACO], 1);
    }
    tick();
}

void
quasar_profile_present(void)
{
    if (!quasar_profile_enabled()) return;
    add(&samples.present_markers, 1);
    tick();
}

void
quasar_profile_cpu_add(enum quasar_cpu_scope scope, uint64_t cpu_ns)
{
    if ((unsigned)scope >= QUASAR_CPU_SCOPE_COUNT || !quasar_profile_cpu_enabled()) return;
    add(&samples.cpu_ns[scope], cpu_ns);
    add(&samples.cpu_calls[scope], 1);
    tick();
}

void
quasar_profile_flush(void)
{
    if (samples.started)
        report(quasar_time_ns());
}

/* Process-local identity for QAS resource lifecycle correlation. */
static atomic_uint_fast64_t quasar_resource_id_counter = ATOMIC_VAR_INIT(1);

uint64_t
quasar_resource_id_next(void)
{
   return atomic_fetch_add_explicit(&quasar_resource_id_counter, 1, memory_order_relaxed);
}
