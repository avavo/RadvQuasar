#include "sgpu_nir.h"
#include "nir.h"
#include "nir_spirv.h"
#include <errno.h>

#ifndef SGPU_MESA_MAJOR
#define SGPU_MESA_MAJOR 24
#endif

static const nir_shader_compiler_options compiler_options = {0};

int sgpu_nir_frontend(const uint32_t *words, size_t bytes,
                     struct nir_shader **out, FILE *dump)
{
    if (!out) return -EINVAL;
    *out = NULL;
    if (!words || bytes < 20 || bytes > 65536 || bytes % 4 ||
        words[0] != 0x07230203 || words[1] != 0x00010000 ||
        !words[3] || words[3] > 512 || words[4]) return -EINVAL;
    /* Bound instruction framing before entering Mesa. Not SPIR-V validation. */
    for (size_t i = 5; i < bytes / 4;) {
        size_t n = words[i] >> 16;
        if (!n || n > bytes / 4 - i) return -EINVAL;
        i += n;
    }
    const struct spirv_to_nir_options options = {
        .environment = NIR_SPIRV_VULKAN,
    };
    glsl_type_singleton_init_or_ref();
#if SGPU_MESA_MAJOR >= 26
    nir_shader *nir = spirv_to_nir(words, bytes / 4, NULL,
        MESA_SHADER_COMPUTE, "main", &options, &compiler_options);
#else
    nir_shader *nir = spirv_to_nir(words, bytes / 4, NULL, 0,
        MESA_SHADER_COMPUTE, "main", &options, &compiler_options);
#endif
    if (!nir) {
        glsl_type_singleton_decref();
        return -EINVAL;
    }
    nir_validate_shader(nir, "Xclipse: spirv_to_nir");
    if (dump) {
#if SGPU_MESA_MAJOR >= 26
        fputs("=== Mesa 26.x spirv_to_nir: raw NIR ===\n", dump);
#else
        fputs("=== Mesa 24.3.4 spirv_to_nir: raw NIR ===\n", dump);
#endif
        nir_print_shader(nir, dump);
    }
    /* Universal Mesa canonicalization only. No hardware instructions here. */
    nir_lower_returns(nir);
    nir_inline_functions(nir);
    nir_remove_non_entrypoints(nir);
    nir_lower_vars_to_ssa(nir);
    bool progress;
    do {
#if SGPU_MESA_MAJOR >= 26
        progress = nir_opt_copy_prop_vars(nir);
#else
        progress = nir_copy_prop(nir);
#endif
        progress |= nir_opt_constant_folding(nir);
        progress |= nir_opt_algebraic(nir);
        progress |= nir_opt_dce(nir);
    } while (progress);
    nir_validate_shader(nir, "Xclipse: canonical NIR");
    if (dump) {
        fputs("=== Canonical NIR, before Xclipse lowering ===\n", dump);
        nir_print_shader(nir, dump);
    }
    *out = nir;
    return 0;
}

void sgpu_nir_destroy(struct nir_shader *nir)
{
    if (!nir) return;
    ralloc_free(nir);
    glsl_type_singleton_decref();
}
