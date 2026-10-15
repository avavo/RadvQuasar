#undef NDEBUG
#include <atomic>
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <thread>
#include <vector>
#include "vulkan/vulkan_core.h"

using mtx_t = std::mutex;
static void mtx_lock(mtx_t *lock) { lock->lock(); }
static void mtx_unlock(mtx_t *lock) { lock->unlock(); }
struct radeon_winsys_bo { uint32_t size; uint64_t va; unsigned char *memory; };
struct radv_meta_state {
   mtx_t mtx;
   struct {
      radeon_winsys_bo *hist_bo = nullptr;
      uint32_t *hist_ptr = nullptr;
      uint64_t hist_va = 0;
      radeon_winsys_bo *quiet_bo = nullptr;
      uint64_t quiet_va = 0;
   } xclipse_bc;
};
struct radv_device { radv_meta_state meta_state; void *ws = nullptr; };
#define RADEON_DOMAIN_GTT 1
#define RADEON_FLAG_CPU_ACCESS 2
#define RADEON_FLAG_NO_INTERPROCESS_SHARING 4
#define RADV_BO_PRIORITY_UPLOAD_BUFFER 5
#define BC_HIST_BYTES (4096u + 1024u * 64u * 4u)
#define BC_QUIET_BYTES 4096u
static unsigned creates, destroys, maps;
static bool fail_create, fail_map;
static VkResult radv_bo_create(radv_device *, void *, uint64_t size, uint64_t alignment, unsigned domain,
                              unsigned flags, unsigned priority, unsigned unused, bool local, radeon_winsys_bo **out)
{
   assert(alignment == 4096 && domain == RADEON_DOMAIN_GTT);
   assert(flags == (RADEON_FLAG_CPU_ACCESS | RADEON_FLAG_NO_INTERPROCESS_SHARING));
   assert(priority == RADV_BO_PRIORITY_UPLOAD_BUFFER && unused == 0 && local);
   ++creates;
   if (fail_create) return VK_ERROR_OUT_OF_DEVICE_MEMORY;
   *out = new radeon_winsys_bo{uint32_t(size), uint64_t(creates) * 0x100000, new unsigned char[size]};
   std::memset((*out)->memory, 0xaa, size);
   return VK_SUCCESS;
}
static void *radv_buffer_map(void *, radeon_winsys_bo *bo)
{
   ++maps;
   return fail_map ? nullptr : bo->memory;
}
static uint64_t radv_buffer_get_va(radeon_winsys_bo *bo) { return bo->va; }
static void radv_bo_destroy(radv_device *, void *, radeon_winsys_bo *bo)
{
   assert(bo);
   ++destroys;
   delete[] bo->memory;
   delete bo;
}
#include "tested_minimal_bcn.inc"

static void reset_counts() { creates = destroys = maps = 0; fail_create = fail_map = false; }
static void check_zero(radeon_winsys_bo *bo)
{
   for (uint32_t i = 0; i < bo->size; ++i) assert(bo->memory[i] == 0);
}

int main()
{
   {
      reset_counts();
      radv_device device;
      radeon_winsys_bo *quiet, *diag, *again;
      uint64_t quiet_va, diag_va, again_va;
      assert(bc_hist_init(&device, false, &quiet, &quiet_va));
      assert(quiet->size == 4096 && device.meta_state.xclipse_bc.hist_ptr == nullptr);
      check_zero(quiet);
      for (unsigned i = 0; i < 1000; ++i) {
         assert(bc_hist_init(&device, false, &again, &again_va));
         assert(again == quiet && again_va == quiet_va);
      }
      assert(creates == 1 && maps == 1 && destroys == 0);
      assert(bc_hist_init(&device, true, &diag, &diag_va));
      assert(diag != quiet && diag_va != quiet_va && diag->size == 266240);
      assert(device.meta_state.xclipse_bc.hist_ptr == reinterpret_cast<uint32_t *>(diag->memory));
      check_zero(diag);
      diag->memory[diag->size - 1] = 0x67;
      assert(bc_hist_init(&device, false, &again, &again_va));
      assert(again == quiet && again_va == quiet_va && destroys == 0);
      assert(bc_hist_init(&device, true, &again, &again_va));
      assert(again == diag && diag->memory[diag->size - 1] == 0x67);
      radv_device_finish_meta_xclipse_bc(&device);
      assert(creates == 2 && maps == 2 && destroys == 2);
      assert(!device.meta_state.xclipse_bc.hist_bo && !device.meta_state.xclipse_bc.quiet_bo);
   }
   for (bool statistics : {false, true}) {
      reset_counts();
      radv_device device;
      radeon_winsys_bo *bo;
      uint64_t va;
      fail_create = true;
      assert(!bc_hist_init(&device, statistics, &bo, &va));
      assert(creates == 1 && maps == 0 && destroys == 0);
      fail_create = false;
      fail_map = true;
      assert(!bc_hist_init(&device, statistics, &bo, &va));
      assert(creates == 2 && maps == 1 && destroys == 1);
      fail_map = false;
      assert(bc_hist_init(&device, statistics, &bo, &va));
      assert(creates == 3 && maps == 2 && destroys == 1);
      radv_device_finish_meta_xclipse_bc(&device);
      assert(destroys == 2);
   }
   {
      reset_counts();
      radv_device device;
      std::vector<std::thread> threads;
      std::atomic<unsigned> complete{0};
      for (unsigned t = 0; t < 16; ++t) {
         threads.emplace_back([&, t] {
            for (unsigned i = 0; i < 256; ++i) {
               const bool statistics = (i + t) & 1;
               radeon_winsys_bo *bo;
               uint64_t va;
               assert(bc_hist_init(&device, statistics, &bo, &va));
               assert(bo->size == (statistics ? 266240u : 4096u));
               assert(bo->va == va);
            }
            ++complete;
         });
      }
      for (auto &thread : threads) thread.join();
      assert(complete == 16 && creates == 2 && maps == 2 && destroys == 0);
      radv_device_finish_meta_xclipse_bc(&device);
      assert(destroys == 2);
   }
   std::puts("minimal_bcn_resources=PASS quiet=4096 diagnostic=266240 transitions=preserved allocation_failures=handled threads=16 calls=4096");
}
