/* Minimal property_get adapter used by Mesa os_misc.c, not a GPU ABI shim. */
#ifndef XCLIPSE_NDK_PROPERTIES_H
#define XCLIPSE_NDK_PROPERTIES_H
#include <sys/system_properties.h>
#include <string.h>
#define PROPERTY_KEY_MAX PROP_NAME_MAX
#define PROPERTY_VALUE_MAX PROP_VALUE_MAX
static inline int property_get(const char *key, char *value, const char *fallback)
{
    int n = __system_property_get(key, value);
    if (!n && fallback) {
        size_t count = strnlen(fallback, PROP_VALUE_MAX - 1);
        memcpy(value, fallback, count);
        value[count] = 0;
        n = (int)count;
    }
    return n;
}
#endif
