/* SPDX-License-Identifier: MIT */
#ifndef QUASAR_TEST_DLFCN_H
#define QUASAR_TEST_DLFCN_H
#include <windows.h>
#include <stdio.h>
#define RTLD_NOW 0
#define RTLD_LOCAL 0
static inline void *dlopen(const char *path, int flags)
{
    (void)flags;
    return (void *)LoadLibraryA(path);
}
static inline void *dlsym(void *module, const char *name)
{
    return (void *)GetProcAddress((HMODULE)module, name);
}
static inline const char *dlerror(void)
{
    static char message[64];
    snprintf(message, sizeof(message), "Windows loader error %lu", GetLastError());
    return message;
}
#endif
