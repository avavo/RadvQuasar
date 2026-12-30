#define _POSIX_C_SOURCE 200809L
#include "qas01_telemetry.h"
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <limits.h>

static int read_line(const char *path, char *buf, size_t size) {
    FILE *f = fopen(path, "r");
    if (!f) return 0;
    if (!fgets(buf, (int)size, f)) { fclose(f); return 0; }
    fclose(f);
    buf[strcspn(buf, "\r\n")] = '\0';
    return 1;
}
size_t qas01_read_thermal(const char *root, struct qas01_thermal_reading *out, size_t capacity) {
    DIR *dir;
    struct dirent *entry;
    size_t count = 0;
    if (!root || !out || capacity == 0 || !(dir = opendir(root))) return 0;
    while ((entry = readdir(dir)) != NULL) {
        char path[PATH_MAX], value[128], type[128];
        char *end = NULL;
        double raw;
        if (strncmp(entry->d_name, "thermal_zone", 12) != 0) continue;
        if (snprintf(path, sizeof(path), "%s/%s/temp", root, entry->d_name) >= (int)sizeof(path)) continue;
        if (!read_line(path, value, sizeof(value))) continue;
        errno = 0; raw = strtod(value, &end);
        if (errno || end == value || *end != '\0') continue;
        if (snprintf(path, sizeof(path), "%s/%s/type", root, entry->d_name) >= (int)sizeof(path)) continue;
        if (!read_line(path, type, sizeof(type))) snprintf(type, sizeof(type), "%.127s", entry->d_name);
        if (count < capacity) {
            snprintf(out[count].zone, sizeof(out[count].zone), "%s", entry->d_name);
            snprintf(out[count].type, sizeof(out[count].type), "%s", type);
            out[count].temperature_c = (raw > 1000.0 || raw < -1000.0) ? raw / 1000.0 : raw;
        }
        count++;
    }
    closedir(dir);
    return count;
}
