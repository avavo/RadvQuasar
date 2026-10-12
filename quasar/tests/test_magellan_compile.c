#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <unistd.h>
#define os_get_total_physical_memory test_physical_memory
#include "radv_magellan_compile.h"

bool test_physical_memory(uint64_t *size) { *size = 7ull << 30; return true; }
static pthread_mutex_t test_lock = PTHREAD_MUTEX_INITIALIZER;
static unsigned active, peak, completed;

static void *worker(void *unused) {
   for (unsigned i = 0; i < 64; i++) {
      bool entered = radv_magellan_compile_begin(true);
      assert(!radv_magellan_compile_begin(true));
      assert(!radv_magellan_compile_begin(false));
      pthread_mutex_lock(&test_lock);
      if (++active > peak) peak = active;
      pthread_mutex_unlock(&test_lock);
      usleep(250);
      pthread_mutex_lock(&test_lock);
      active--; completed++;
      pthread_mutex_unlock(&test_lock);
      radv_magellan_compile_end(false);
      radv_magellan_compile_end(entered);
   }
   return NULL;
}
int main(void) {
   pthread_t threads[16];
   for (unsigned i = 0; i < 16; i++) assert(!pthread_create(&threads[i], NULL, worker, NULL));
   for (unsigned i = 0; i < 16; i++) assert(!pthread_join(threads[i], NULL));
   assert(completed == 1024 && active == 0 && radv_magellan_compile_active == 0);
   assert(peak <= radv_magellan_compile_limit && peak > 1);
   printf("PASS: 1024 concurrent compiler scopes, limit=%u peak=%u nested and non-target bypass, all tokens released\n",
          radv_magellan_compile_limit, peak);
}
