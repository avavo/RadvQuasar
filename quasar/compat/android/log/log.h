/* NDK-only Mesa compiler build: no platform-private liblog dependency. */
#ifndef XCLIPSE_NDK_LOG_H
#define XCLIPSE_NDK_LOG_H
#include <android/log.h>
#define LOG_PRI(priority, tag, ...) __android_log_print(priority, tag, __VA_ARGS__)
#endif
