#ifndef SGPU_LAYOUT_H
#define SGPU_LAYOUT_H
#include <stdint.h>
/* max is exclusive; returns 0, -EINVAL or -ERANGE on the target platform. */
int sgpu_memory_layout(uint64_t start, uint64_t max, uint64_t alignment,
                       uint64_t size, uint64_t *address);
#endif
