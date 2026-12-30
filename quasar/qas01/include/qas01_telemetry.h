#ifndef QAS01_TELEMETRY_H
#define QAS01_TELEMETRY_H
#include <stddef.h>
#ifdef __cplusplus
extern "C" {
#endif
struct qas01_thermal_reading { char zone[256]; char type[128]; double temperature_c; };
/* Returns total discovered readings; writes at most capacity entries. */
size_t qas01_read_thermal(const char *root, struct qas01_thermal_reading *out, size_t capacity);
#ifdef __cplusplus
}
#endif
#endif
