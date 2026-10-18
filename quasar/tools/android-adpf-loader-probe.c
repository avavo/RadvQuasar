/* SPDX-License-Identifier: MIT */
#define _GNU_SOURCE
#include <dlfcn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <vulkan/vulkan_core.h>

static void describe(const char *name, void *library)
{
    const char *error = library ? NULL : dlerror();
    printf("%s loaded=%d error=%s\n", name, library != NULL, error ? error : "none");
    if (!library)
        return;
    void *symbol = dlsym(library, "APerformanceHint_getManager");
    Dl_info owner = {0};
    if (symbol && dladdr(symbol, &owner))
        printf("hint_symbol=%p owner=%s\n", symbol, owner.dli_fname);
}

int quasar_adpf_loader_probe(int argc, char **argv)
{
    const int flags = RTLD_NOW | RTLD_LOCAL | RTLD_NODELETE;
    if (argc > 1 && strcmp(argv[1], "retry") == 0)
        describe("initial_libandroid", dlopen("libandroid.so", flags));
    if (argc > 1 && (strcmp(argv[1], "crypto") == 0 || strcmp(argv[1], "retry") == 0)) {
        void *crypto = dlopen("/system/lib64/libcrypto.so", flags);
        describe("platform_crypto", crypto);
        if (crypto) {
            void *symbol = dlsym(crypto, "OpenSSL_add_all_algorithms");
            Dl_info owner = {0};
            printf("crypto_symbol=%p\n", symbol);
            if (symbol && dladdr(symbol, &owner))
                printf("crypto_owner=%s\n", owner.dli_fname);
        }
    }
    void *library = dlopen("libandroid.so", flags);
    describe("libandroid", library);
    library = dlopen("/system/lib64/libandroid.so", flags);
    describe("absolute_libandroid", library);
    return 0;
}

#ifndef QUASAR_ADPF_PROBE_LIBRARY
int main(int argc, char **argv)
{
    if (argc > 2 && (strcmp(argv[1], "namespace") == 0 || strcmp(argv[1], "namespace-preload") == 0)) {
        if (strcmp(argv[1], "namespace-preload") == 0) {
            char *arguments[] = {argv[0], "crypto"};
            quasar_adpf_loader_probe(2, arguments);
        }
        const char *hooks = getenv("ADRENOTOOLS_HOOKS_PATH");
        if (!hooks)
            return 2;
        char tools_path[1024];
        snprintf(tools_path, sizeof(tools_path), "%s/libadrenotools.so", hooks);
        void *tools = dlopen(tools_path, RTLD_NOW | RTLD_LOCAL);
        void *(*open_driver)(int, int, const char *, const char *, const char *,
                            const char *, const char *, void **) =
            tools ? dlsym(tools, "adrenotools_open_libvulkan") : NULL;
        if (!open_driver) {
            describe("adrenotools", NULL);
            return 1;
        }
        void *library = open_driver(RTLD_NOW, 1, NULL, hooks, argv[2],
                                    "libquasar_adpf_probe.so", NULL, NULL);
        describe("namespace_probe", library);
        int (*probe)(int, char **) = library ? dlsym(library, "quasar_adpf_loader_probe") : NULL;
        if (!probe) {
            PFN_vkCreateInstance create = library ? dlsym(library, "vkCreateInstance") : NULL;
            if (!create)
                return 1;
            VkApplicationInfo app = {.sType=VK_STRUCTURE_TYPE_APPLICATION_INFO, .apiVersion=VK_API_VERSION_1_1};
            VkInstanceCreateInfo ci = {.sType=VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO, .pApplicationInfo=&app};
            VkInstance instance = VK_NULL_HANDLE;
            printf("namespace_instance_result=%d\n", create(&ci, NULL, &instance));
            if (instance) {
                PFN_vkDestroyInstance destroy = dlsym(library, "vkDestroyInstance");
                if (destroy)
                    destroy(instance, NULL);
            }
            return 0;
        }
        char *arguments[] = {argv[0], argc > 3 ? argv[3] : "retry"};
        return probe(2, arguments);
    }
    return quasar_adpf_loader_probe(argc, argv);
}
#else
__attribute__((constructor)) static void probe_namespace_load(void)
{
    char *mode = getenv("QUASAR_ADPF_PROBE_MODE");
    if (mode) {
        char *arguments[] = {"adpf-probe", mode};
        quasar_adpf_loader_probe(2, arguments);
        fflush(stdout);
    }
}
#endif
