/* Copyright 2026 Quasar. SPDX-License-Identifier: MIT */
#define dlopen test_open
#define dlsym test_symbol
#define dlclose test_close
#define dlerror test_error
#include "vk_android_performance_loader.h"
#undef dlopen
#undef dlsym
#undef dlclose
#undef dlerror
#include <assert.h>
#include <stdio.h>

enum { NORMAL, OTHER, LOADED, NO_PLATFORM, NO_SYMBOL, RETRY_FAIL, SUCCESS };
static int scenario, android_calls, platform_opens, android_closes, platform_closes, existing_closes;
static int android_token, platform_token, existing_token, symbol_token;
void *test_open(const char *name, int flags)
{
    assert(!(flags & RTLD_GLOBAL));
    if (!strcmp(name, "libandroid.so")) {
        assert(flags & RTLD_NODELETE);
        ++android_calls;
        return scenario == NORMAL || (scenario == SUCCESS && android_calls == 2) ? &android_token : NULL;
    }
    if (!strcmp(name, "libcrypto.so")) {
        assert(flags & RTLD_NOLOAD);
        return scenario == LOADED ? &existing_token : NULL;
    }
    assert(!strcmp(name, "/system/lib64/libcrypto.so"));
    assert(flags & RTLD_NODELETE);
    ++platform_opens;
    return scenario == NO_PLATFORM ? NULL : &platform_token;
}
void *test_symbol(void *handle, const char *name)
{
    assert(handle == &platform_token && !strcmp(name, "OpenSSL_add_all_algorithms"));
    return scenario == NO_SYMBOL ? NULL : &symbol_token;
}
char *test_error(void)
{
    return scenario == OTHER ? "unrelated missing dependency" :
        "cannot locate OpenSSL_add_all_algorithms referenced by libsqlite.so";
}
int test_close(void *handle)
{
    if (handle == &android_token) ++android_closes;
    else if (handle == &platform_token) ++platform_closes;
    else if (handle == &existing_token) ++existing_closes;
    else assert(0);
    return 0;
}
int main(void)
{
    for (scenario = NORMAL; scenario <= SUCCESS; ++scenario) {
        android_calls = platform_opens = android_closes = platform_closes = existing_closes = 0;
        void *dependency = (void *)1;
        void *library = vk_android_performance_open(&dependency);
        if (scenario == NORMAL) {
            assert(library == &android_token && !dependency && android_calls == 1 && !platform_opens);
        } else if (scenario == SUCCESS) {
            assert(library == &android_token && dependency == &platform_token && android_calls == 2 && platform_opens == 1);
        } else {
            assert(!library && !dependency);
            if (scenario == OTHER) assert(android_calls == 1 && !platform_opens);
            if (scenario == LOADED) assert(existing_closes == 1 && !platform_opens);
            if (scenario == NO_SYMBOL || scenario == RETRY_FAIL) assert(platform_closes == 1);
        }
        vk_android_performance_close(library, dependency);
        assert(android_closes == (library != NULL));
        if (scenario == SUCCESS) assert(platform_closes == 1);
    }
    puts("android_performance_loader_test=PASS cases=7 global_symbol_injection=none");
    return 0;
}
