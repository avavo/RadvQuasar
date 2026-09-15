#include "sgpu_memory.h"
#include <stdlib.h>
#include <string.h>

int main(int argc, char **argv)
{
    const char *node = "/dev/dri/renderD128", *heap = NULL;
    bool exercise = false, map_import = false;
    for (int i = 1; i < argc; ++i) {
        if (!strcmp(argv[i], "--memory"))
            exercise = true;
        else if (!strcmp(argv[i], "--map-import"))
            map_import = true;
        else if (!strcmp(argv[i], "--heap") && i + 1 < argc) {
            heap = argv[++i];
            exercise = true;
        } else if (!strcmp(argv[i], "--node") && i + 1 < argc)
            node = argv[++i];
        else {
            fprintf(stderr, "Usage: %s [--node PATH] [--memory | --heap PATH [--map-import]]\n"
                    "Default: query only. --memory: native 64 KiB GTT/CPU/VA test.\n"
                    "--heap: allocate 64 KiB from the named DMA heap and import via PRIME.\n"
                    "No GPU commands are submitted. Each run owns a fresh DRM fd.\n", argv[0]);
            return !strcmp(argv[i], "--help") ? EXIT_SUCCESS : EXIT_FAILURE;
        }
    }
    if (map_import && !heap) {
        fprintf(stderr, "--map-import requires --heap\n");
        return EXIT_FAILURE;
    }
    return sgpu_memory_probe(node, exercise, heap, map_import, stdout) ? EXIT_FAILURE : EXIT_SUCCESS;
}
