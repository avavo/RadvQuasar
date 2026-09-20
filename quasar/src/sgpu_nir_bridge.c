#include "sgpu_nir.h"
#include "sgpu_config.h"
#include "sgpu_program.h"
#include "sgpu_xir.h"
#include "sgpu_xir_prog.h"
#include "nir.h"
#include <errno.h>
#include <stdlib.h>
#include <string.h>

/* Digest of the lowered program and the resource table it was lowered
 * against.  Two shaders that produce different XIR, or the same XIR against a
 * different binding table, must not share a cache entry; hashing the
 * structural form rather than the encoded image means the digest is also
 * defined for programs the encoder later refuses. */
static uint64_t
program_digest(const struct sgpu_xirp_program *prog,
               const struct sgpu_xirp_bindings *bind)
{
    uint64_t h = 1469598103934665603ull;
    unsigned i, b;
    const unsigned char *p;
    size_t n;

    p = (const unsigned char *)&prog->count;
    for (b = 0; b < sizeof(prog->count); b++) { h ^= p[b]; h *= 1099511628211ull; }
    for (i = 0; i < prog->count && i < SGPU_XIRP_MAX_INSTRS; i++) {
        /* Field by field rather than memcmp of the struct: padding bytes are
         * not part of the program and must not be part of the key. */
        const struct sgpu_xirp_instr *in = &prog->instr[i];
        const uint32_t fields[] = {in->opcode, in->dst, in->src0, in->src1,
                                   in->src2, in->imm, in->set, in->binding,
                                   in->byte_offset, in->alu};
        for (n = 0; n < sizeof(fields) / sizeof(fields[0]); n++)
            for (b = 0; b < 4; b++) {
                h ^= (fields[n] >> (b * 8)) & 0xffu;
                h *= 1099511628211ull;
            }
    }
    h ^= bind->count; h *= 1099511628211ull;
    for (i = 0; i < bind->count && i < SGPU_XIRP_MAX_RESOURCES; i++) {
        const uint32_t fields[] = {bind->resource[i].set, bind->resource[i].binding,
                                   bind->resource[i].bytes};
        for (n = 0; n < sizeof(fields) / sizeof(fields[0]); n++)
            for (b = 0; b < 4; b++) {
                h ^= (fields[n] >> (b * 8)) & 0xffu;
                h *= 1099511628211ull;
            }
    }
    /* The identity of the compiler that will turn this into bytes. */
    h ^= SGPU_ABI_VERSION; h *= 1099511628211ull;
    h ^= SGPU_CODEGEN_VERSION; h *= 1099511628211ull;
    return h;
}

int sgpu_nir_compile_program_full(struct nir_shader *nir,
                                  const struct sgpu_xir_resource *resource,
                                  uint32_t *destination, size_t bytes, FILE *log,
                                  struct sgpu_shader_usage *usage,
                                  uint64_t *digest_out)
{
    if (usage) memset(usage, 0, sizeof(*usage));
    if (digest_out) *digest_out = 0;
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
                .add_reg_reg = true, .alu_vop2 = true, .alu_vop1 = true,
                .add_literal = true,
                .compare_select = true, .const_value = true,
                .local_id_x = true, .scale_address = true, .vaddr_addressing = true,
                .local_id_xy_8x8 = true, .workgroup_id_x = true,
            };
            rc = sgpu_xirp_encode_usage(&prog, &bindings, &profile, destination, bytes,
                                        usage);
            if (!rc && digest_out) *digest_out = program_digest(&prog, &bindings);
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
                    fprintf(log, "\nradv_nir_bridge program_digest=0x%016llx"
                            " xir_digest=0x%016llx vgprs=%u sgprs=%u exec_bytes=%u\n",
                            (unsigned long long)h,
                            (unsigned long long)(digest_out ? *digest_out : 0),
                            usage ? usage->num_vgprs : 0, usage ? usage->num_sgprs : 0,
                            usage ? usage->exec_bytes : 0);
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
    /* The legacy path reports no usage and no digest: its caller must not
     * install or cache the result.  Leaving both zeroed is what makes that
     * fail closed rather than silently reusing the explicit path's numbers. */
    return rc;
}

int sgpu_nir_compile_program(struct nir_shader *nir,
                             const struct sgpu_xir_resource *resource,
                             uint32_t *destination, size_t bytes, FILE *log)
{
    return sgpu_nir_compile_program_full(nir, resource, destination, bytes, log,
                                         NULL, NULL);
}
