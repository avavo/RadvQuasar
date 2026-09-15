#include "sgpu_layout.h"
#include <errno.h>

int sgpu_memory_layout(uint64_t start, uint64_t max, uint64_t alignment,
                       uint64_t size, uint64_t *address)
{
    if (!address || !size || !alignment || (alignment & (alignment - 1)) ||
        size % alignment || start > UINT64_MAX - (alignment - 1))
        return -EINVAL;
    uint64_t base = (start + alignment - 1) & ~(alignment - 1);
    if (base >= max || size > max - base)
        return -ERANGE;
    *address = base;
    return 0;
}
