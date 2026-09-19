#include "sgpu_nir.h"
#include "sgpu_program.h"
#include "sgpu_xir.h"
#include "sgpu_xir_prog.h"
#include "nir.h"
#include <errno.h>
#include <stdlib.h>
#include <string.h>

int sgpu_nir_compile_program(struct nir_shader *nir,
                             const struct sgpu_xir_resource *resource,
                             uint32_t *destination, size_t bytes, FILE *log)
{
    if (!nir || !resource || !destination || bytes < SGPU_ADD_PROGRAM_BYTES)
        return -EINVAL;
    /* What the caller actually hands us is the thing to design against, and
     * guessing it once already cost a wrong assumption. SGPU_NIR_DUMP=1 prints
     * the shader exactly as it arrives at this seam. */
    if (log && getenv("SGPU_NIR_DUMP")) {
        fprintf(log, "==== sgpu_nir_compile_program: NIR as received ====\n");
        nir_print_shader(nir, log);
        fprintf(log, "==== end NIR ====\n");
    }
    if (resource->set || resource->binding || resource->bytes != 65536)
        return -ENOTSUP;

    /* RADV has already run nir_lower_explicit_io by the time it reaches this
     * seam, so try that form first and fall back to the deref form that
     * Quasar's own frontend produces. The legacy path below is untouched and
     * keeps its regressions. */
    {
        struct sgpu_xirp_program prog;
        struct sgpu_xirp_bindings bindings;
        int rc = sgpu_nir_lower_explicit(nir, &prog, &bindings, resource->bytes, log);
        if (!rc) {
            /* Exactly the opt-ins the SM-S926B has executed: per-lane launch
             * value, x4 address scale, register-supplied addresses, the second
             * descriptor slot and a parameterised store offset. */
            const struct sgpu_xirp_profile profile = {
                .store_byte_offset = true, .second_descriptor = true,
                .local_id_x = true, .scale_address = true, .vaddr_addressing = true,
            };
            rc = sgpu_xirp_encode_profile(&prog, &bindings, &profile, destination, bytes);
            if (log) {
                fprintf(log, "radv_nir_bridge path=explicit rc=%d resources=%u bytes=%u"
                        " nir_owned_by_caller=1\n", rc, bindings.count,
                        rc ? 0u : SGPU_ADD_PROGRAM_BYTES);
                /* Print the head of the image so it can be compared against the
                 * program the device already executed in 2026-09-19-address-01,
                 * whose words are pinned in tests/test_xirp_multi.c. */
                if (!rc) {
                    uint64_t h = 1469598103934665603ull;
                    unsigned i;
                    for (i = 0; i < SGPU_ADD_PROGRAM_BYTES / 4; i++) {
                        unsigned b;
                        for (b = 0; b < 4; b++) {
                            h ^= (destination[i] >> (b * 8)) & 0xffu;
                            h *= 1099511628211ull;
                        }
                    }
                    fprintf(log, "radv_nir_bridge program_words");
                    for (i = 0; i < 18; i++) fprintf(log, " %08x", destination[i]);
                    fprintf(log, "\nradv_nir_bridge program_digest=0x%016llx\n",
                            (unsigned long long)h);
                }
            }
            return rc;
        }
    }

    struct sgpu_shader_ir semantic;
    int rc = sgpu_nir_lower(nir, &semantic, log);
    if (rc) return rc;
    struct sgpu_xir xir;
    rc = sgpu_xir_lower(&semantic, &xir);
    if (rc) return rc;

    uint32_t *program = malloc(SGPU_ADD_PROGRAM_BYTES);
    if (!program) return -ENOMEM;
    rc = sgpu_xir_emit(&xir, resource, program, SGPU_ADD_PROGRAM_BYTES);
    if (!rc) {
        memcpy(destination, program, SGPU_ADD_PROGRAM_BYTES);
        if (log)
            fprintf(log, "radv_nir_bridge path=deref rc=0 bytes=%u gpu_opened=0"
                    " nir_owned_by_caller=1\n", SGPU_ADD_PROGRAM_BYTES);
    }
    free(program);
    return rc;
}
