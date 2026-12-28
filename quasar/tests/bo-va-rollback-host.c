/* SPDX-License-Identifier: MIT */
#ifdef NDEBUG
#undef NDEBUG
#endif
#include <assert.h>
#include <stdbool.h>
#include <stdint.h>

#define AMDGPU_VA_OP_UNMAP 7
#define align64(a, b) (((a) + (b) - 1) & ~((b) - 1))

struct radv_amdgpu_winsys {
   struct { uint64_t virtual_address_alignment; } info;
};
struct unmap_call { uint32_t handle; uint64_t size, va; };
static struct unmap_call calls[2];
static unsigned count;
static int
radv_amdgpu_bo_va_op(struct radv_amdgpu_winsys *ws, uint32_t handle, uint64_t offset,
                     uint64_t size, uint64_t va, uint32_t flags, uint64_t internal, uint32_t op)
{
   (void)ws;
   assert(count < 2 && !offset && !flags && !internal && op == AMDGPU_VA_OP_UNMAP);
   calls[count++] = (struct unmap_call){handle, size, va};
   return 0;
}

/* Extracted from the production winsys by the test runner. */
#include "tested_bo_rollback.inc"

int
main(void)
{
   const uint64_t alignments[] = {4096, 65536};
   for (unsigned i = 0; i < sizeof(alignments) / sizeof(alignments[0]); ++i) {
      struct radv_amdgpu_winsys ws = {.info.virtual_address_alignment = alignments[i]};
      const uint64_t va = UINT64_C(0x1000000), size = 0x12345;
      count = 0;
      radv_amdgpu_bo_unmap_va(&ws, 42, va, size, false, false);
      assert(count == 0);
      radv_amdgpu_bo_unmap_va(&ws, 42, va, size, true, false);
      assert(count == 1 && calls[0].handle == 42 && calls[0].size == size && calls[0].va == va);
      count = 0;
      radv_amdgpu_bo_unmap_va(&ws, 42, va, size, true, true);
      assert(count == 2 && calls[0].handle == 42 && calls[1].handle == 42);
      assert(calls[0].size == alignments[i] && calls[0].va == va + align64(size, alignments[i]));
      assert(calls[1].size == size && calls[1].va == va);
   }
   return 0;
}
