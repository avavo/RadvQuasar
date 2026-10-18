#define _GNU_SOURCE
#include <dlfcn.h>
#include <inttypes.h>
#include <stdint.h>
#include <stdio.h>

int main(int argc, char **argv)
{
   if (argc != 2)
      return 2;
   void *handle = dlopen(argv[1], RTLD_NOW | RTLD_LOCAL);
   if (!handle) {
      fprintf(stderr, "DLOPEN_FAIL %s\n", dlerror());
      return 1;
   }
   void *symbol = dlsym(handle, "NtGetContextThread");
   Dl_info info;
   if (!symbol || !dladdr(symbol, &info)) {
      fprintf(stderr, "SYMBOL_FAIL %s\n", dlerror());
      return 1;
   }
   uintptr_t base = (uintptr_t)info.dli_fbase;
   printf("DLOPEN_PASS base=%p NtGetContextThread=+%" PRIxPTR "\n",
          info.dli_fbase, (uintptr_t)symbol - base);
   printf("patch_site=%08" PRIx32 "\n", *(const uint32_t *)(base + 0x5c6d4));
   dlclose(handle);
   puts("DLCLOSE_PASS");
   return 0;
}
