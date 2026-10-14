/* Copyright 2026 Quasar. SPDX-License-Identifier: MIT
 * CPU-only loader/service diagnostic. Never creates a hint session or runs GPU work.
 */
#define _GNU_SOURCE
#include <dlfcn.h>
#include <stdio.h>
#include <string.h>

int main(int argc, char **argv)
{
    if (argc != 2) return 2;
    setvbuf(stdout, NULL, _IONBF, 0);
    const char *mode = argv[1];
    void *crypto = NULL;
    if (!strcmp(mode, "crypto-local") || !strcmp(mode, "crypto-global") || !strcmp(mode, "crypto-coexist")) {
        crypto = dlopen("/system/lib64/libcrypto.so", RTLD_NOW |
            (!strcmp(mode, "crypto-global") ? RTLD_GLOBAL : RTLD_LOCAL));
        printf("system_crypto_loaded=%d error=%s\n", crypto != NULL, crypto ? "none" : dlerror());
        if (!crypto) return 1;
        void *symbol = dlsym(crypto, "OpenSSL_add_all_algorithms");
        Dl_info info = {0};
        if (symbol) dladdr(symbol, &info);
        printf("required_crypto_symbol=%d owner=%s\n", symbol != NULL, info.dli_fname ? info.dli_fname : "none");
    } else if (strcmp(mode, "normal") && strcmp(mode, "absolute")) return 2;
    const char *path = !strcmp(mode, "absolute") ? "/system/lib64/libandroid.so" : "libandroid.so";
    void *library = dlopen(path, RTLD_NOW | RTLD_LOCAL | RTLD_NODELETE);
    printf("libandroid_loaded=%d error=%s\n", library != NULL, library ? "none" : dlerror());
    if (!library) { if (crypto) dlclose(crypto); return 1; }
    void *(*manager)(void) = (void *(*)(void))dlsym(library, "APerformanceHint_getManager");
    printf("public_adpf_entrypoint=%d\n", manager != NULL);
    if (manager) {
        Dl_info info = {0}; dladdr((void *)manager, &info);
        printf("adpf_owner=%s manager_available=%d\n", info.dli_fname ? info.dli_fname : "none", manager() != NULL);
    }
    if (!strcmp(mode, "crypto-coexist")) {
        void *guest = dlopen("/data/user/0/com.winlator.vanilla/files/imagefs/usr/lib/libcrypto.so", RTLD_NOW | RTLD_LOCAL);
        void *modern = guest ? dlsym(guest, "EVP_MD_fetch") : NULL;
        Dl_info info = {0}; if (modern) dladdr(modern, &info);
        printf("guest_crypto_loaded=%d modern_symbol=%d owner=%s\n", guest != NULL, modern != NULL,
            info.dli_fname ? info.dli_fname : "none");
        if (guest) dlclose(guest);
    }
    dlclose(library);
    if (crypto) dlclose(crypto);
    puts("adpf_loader_probe=DONE gpu=none sessions=none");
    return manager ? 0 : 1;
}
