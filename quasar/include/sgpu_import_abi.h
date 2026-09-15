#ifndef SGPU_IMPORT_ABI_H
#define SGPU_IMPORT_ABI_H
#include <stdint.h>
#include <stddef.h>

/* Narrow ABI confirmed against the local AArch64 libdrm_sgpu.so.
 * See docs/LOCAL_FINDINGS.md for hashes and disassembly addresses.
 * This is not a replacement for the complete vendor libdrm headers.
 */
enum { SGPU_IMPORT_DMA_BUF_FD = 2 };
struct sgpu_import_result {
    void *buf_handle;
    uint64_t alloc_size;
};
_Static_assert(sizeof(void *) == 8, "Captured import ABI is 64-bit only");
_Static_assert(sizeof(struct sgpu_import_result) == 16, "Import result ABI");
_Static_assert(offsetof(struct sgpu_import_result, alloc_size) == 8, "Import size offset");

struct sgpu_import_api {
    int (*initialize)(int, uint32_t *, uint32_t *, void **);
    int (*deinitialize)(void *);
    int (*import_bo)(void *, int, uint32_t, struct sgpu_import_result *);
    int (*free_bo)(void *);
};
#endif
