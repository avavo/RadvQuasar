#ifndef SGPU_MEMORY_H
#define SGPU_MEMORY_H

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include "sgpu_layout.h"

/* A diagnostic session owns a fresh DRM fd/VM. Not a general VA allocator.
 * Uses the Samsung sgpu_drm.h selected at build time, never vendor libdrm.
 * Returns 0 on success or a negative errno; every syscall is logged.
 * NULL heap: native GTT allocation, CPU check and VA map/unmap.
 * Non-NULL heap: DMA_HEAP allocation and PRIME import; map_import additionally
 * maps/unmaps the imported handle, without CPU/GPU access.
 * exercise=false performs identity and DEV_INFO queries only.
 */
int sgpu_memory_probe(const char *node, bool exercise, const char *heap,
                       bool map_import, FILE *log);

#endif
