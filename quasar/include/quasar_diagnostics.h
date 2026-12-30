/* SPDX-License-Identifier: MIT */
#ifndef QUASAR_DIAGNOSTICS_H
#define QUASAR_DIAGNOSTICS_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __ANDROID__
#include <android/log.h>
#endif

#ifdef __cplusplus
extern "C" {
#endif

enum quasar_cpu_scope {
    QUASAR_CPU_DECODE,
    QUASAR_CPU_SUBMIT,
    QUASAR_CPU_PIPELINE,
    QUASAR_CPU_COMPILE,
    QUASAR_CPU_ACO,
    QUASAR_CPU_SCOPE_COUNT
};

uint64_t quasar_resource_id_next(void);
int quasar_diag_level(void);
void quasar_diag_write(int priority, const char *tag, const char *format, ...)
    __attribute__((format(printf, 3, 4)));
bool quasar_profile_enabled(void);
bool quasar_profile_cpu_enabled(void);
uint64_t quasar_time_ns(void);
uint64_t quasar_cpu_time_ns(void);
void quasar_profile_submit(uint64_t wall_ns);
void quasar_profile_wait(uint64_t wall_ns);
void quasar_profile_pipeline(uint64_t wall_ns, uint32_t pipelines, uint32_t geometry_pipelines);
void quasar_profile_pipeline_timed(uint64_t wall_ns, uint64_t cpu_ns, uint32_t pipelines,
                                   uint32_t geometry_pipelines);
void quasar_profile_compute_pipeline(uint64_t wall_ns, uint64_t cpu_ns, uint32_t pipelines);
void quasar_profile_compile_gate(uint64_t wait_ns, bool waited, uint32_t limit, uint32_t peak);
void quasar_profile_aco(uint64_t wall_ns, uint64_t cpu_ns);
void quasar_profile_present(void);
void quasar_profile_frame(bool performance_hint, void (*hint)(void));
void quasar_diag_build(void);
void quasar_profile_cpu_add(enum quasar_cpu_scope scope, uint64_t cpu_ns);
void quasar_profile_flush(void);

#ifdef __cplusplus
}
#endif

#define QUASAR_DIAG(priority, tag, ...) do { \
    const int quasar_priority_ = (priority); \
    if (quasar_priority_ >= 6 || quasar_diag_level() >= 1) \
        quasar_diag_write(quasar_priority_, tag, __VA_ARGS__); \
} while (0)

#define QUASAR_TRACE(...) do { \
    if (quasar_diag_level() >= 2) \
        quasar_diag_write(4, "QUASAR", __VA_ARGS__); \
} while (0)

#define QUASAR_CPU_BEGIN() \
    const uint64_t quasar_cpu_start_ = quasar_profile_cpu_enabled() ? quasar_cpu_time_ns() : 0
#define QUASAR_CPU_END(scope) do { \
    if (quasar_cpu_start_) { \
        const uint64_t quasar_cpu_end_ = quasar_cpu_time_ns(); \
        if (quasar_cpu_end_ >= quasar_cpu_start_) \
            quasar_profile_cpu_add(scope, quasar_cpu_end_ - quasar_cpu_start_); \
    } \
} while (0)

#endif
