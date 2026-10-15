/* SPDX-License-Identifier: MIT */
#include "quasar_bo_pool.h"
#include "quasar_diagnostics.h"
#include <assert.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <windows.h>

int quasar_diag_level(void) { return 0; }
void quasar_diag_write(int priority, const char *tag, const char *format, ...) { (void)priority; (void)tag; (void)format; }
static atomic_uint allocated, freed;
static void *new_object(void) { void *p = malloc(8); assert(p); atomic_fetch_add(&allocated, 1); return p; }
static void release_object(void *object, void *context) { (void)context; free(object); atomic_fetch_add(&freed, 1); }
static struct quasar_bo_key key = {4096, 4096, 7, 2};
static DWORD WINAPI worker(void *context)
{
   struct quasar_bo_pool *pool = context;
   for (unsigned i = 0; i < 20000; ++i) {
      void *object = quasar_bo_pool_take(pool, key);
      if (!object) object = new_object();
      if (!quasar_bo_pool_put(pool, key, object)) release_object(object, NULL);
   }
   return 0;
}
int main(void)
{
   struct quasar_bo_pool *a = quasar_bo_pool_create(8192, 2);
   struct quasar_bo_pool *b = quasar_bo_pool_create(8192, 2);
   assert(a && b);
   void *first = new_object();
   assert(quasar_bo_pool_put(a, key, first));
   assert(!quasar_bo_pool_take(b, key));
   for (unsigned field = 0; field < 4; ++field) {
      struct quasar_bo_key mismatch = key;
      if (field == 0) ++mismatch.bytes;
      if (field == 1) ++mismatch.alignment;
      if (field == 2) ++mismatch.flags;
      if (field == 3) ++mismatch.domain;
      assert(!quasar_bo_pool_take(a, mismatch));
   }
   assert(quasar_bo_pool_take(a, key) == first);
   release_object(first, NULL);
   assert(quasar_bo_pool_put(a, key, new_object()));
   assert(quasar_bo_pool_put(a, key, new_object()));
   void *extra = new_object();
   assert(!quasar_bo_pool_put(a, key, extra));
   release_object(extra, NULL);
   struct quasar_bo_key overflow = key; overflow.bytes = UINT64_MAX;
   assert(!quasar_bo_pool_put(b, overflow, (void *)1));
   HANDLE threads[8];
   for (unsigned i = 0; i < 8; ++i) { threads[i] = CreateThread(NULL, 0, worker, i & 1 ? a : b, 0, NULL); assert(threads[i]); }
   quasar_bo_pool_close(a, release_object, NULL);
   assert(!quasar_bo_pool_take(a, key));
   assert(!quasar_bo_pool_put(a, key, (void *)1));
   assert(WaitForMultipleObjects(8, threads, TRUE, INFINITE) == WAIT_OBJECT_0);
   for (unsigned i = 0; i < 8; ++i) CloseHandle(threads[i]);
   quasar_bo_pool_destroy(a, release_object, NULL);
   quasar_bo_pool_destroy(b, release_object, NULL);
   assert(atomic_load(&allocated) == atomic_load(&freed));
   const uint64_t limit = UINT64_C(8) << 30;
   const uint64_t request = UINT64_C(2) << 20;
   assert(!quasar_memory_guard(limit - request, request));
   assert(quasar_memory_guard(limit - request + 1, request));
   assert(quasar_memory_guard(UINT64_MAX, request));
   assert(quasar_memory_guard(0, UINT64_MAX));
   assert(!quasar_memory_guard(UINT64_MAX, request - 1));
   puts("PASS bo_pool concurrent_cycles=160000 owner_isolation=PASS close_races=PASS all_objects_released=PASS allocation_overflow=PASS");
   return 0;
}
