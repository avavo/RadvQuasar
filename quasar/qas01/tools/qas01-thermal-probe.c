#include "qas01_telemetry.h"
#include <stdio.h>
#include <stdlib.h>
int main(int argc, char **argv) {
    const char *root = argc > 1 ? argv[1] : "/sys/class/thermal";
    struct qas01_thermal_reading readings[128];
    size_t total = qas01_read_thermal(root, readings, 128);
    size_t shown = total < 128 ? total : 128;
    for (size_t i = 0; i < shown; ++i)
        printf("%s (%s): %.3f C [measured/read-only]\\n",
               readings[i].zone, readings[i].type, readings[i].temperature_c);
    if (!total) fprintf(stderr, "No readable thermal zones under %s\\n", root);
    return total > 128 ? 2 : 0;
}
