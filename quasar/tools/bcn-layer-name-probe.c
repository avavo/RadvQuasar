#include <dlfcn.h>
#include <stdbool.h>
#include <stdio.h>

int main(int argc, char **argv)
{
    if (argc != 2) {
        fprintf(stderr, "usage: %s <installed libbcn_layer.so>\n", argv[0]);
        return 2;
    }
    void *lib = dlopen(argv[1], RTLD_NOW | RTLD_LOCAL);
    if (!lib) {
        fprintf(stderr, "dlopen: %s\n", dlerror());
        return 2;
    }
    bool (*is_xclipse)(const char *) = (bool (*)(const char *))dlsym(lib, "_Z10is_xclipsePKc");
    if (!is_xclipse) {
        fprintf(stderr, "is_xclipse unavailable: %s\n", dlerror());
        dlclose(lib);
        return 2;
    }
    const char *names[] = {
        "Quasar MAGELLAN Mesa 26.3.0-devel",
        "Wrapper(Quasar MAGELLAN Mesa 26.3.0-devel)",
        "Quasar Xclipse 940 MAGELLAN Mesa 26.3.0-devel",
        "Wrapper(Quasar Xclipse 940 MAGELLAN Mesa 26.3.0-devel)",
        "Samsung Xclipse 940",
        "Quasar PHOENIX Mesa 26.3.0-devel",
    };
    const bool expected[] = {false, false, true, true, true, false};
    unsigned wrong = 0;
    for (unsigned i = 0; i < sizeof(names) / sizeof(names[0]); i++) {
        bool actual = is_xclipse(names[i]);
        printf("name_case=%u xclipse=%u expected=%u name=%s\n", i, actual, expected[i], names[i]);
        wrong += actual != expected[i];
    }
    dlclose(lib);
    printf("bcn_layer_name=%s cases=6 wrong=%u gpu_tested=0\n", wrong ? "FAIL" : "PASS", wrong);
    return wrong ? 1 : 0;
}
