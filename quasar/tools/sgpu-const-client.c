/* Objective 4, first increment: literal materialisation on hardware.
 *
 * This closes the long-standing "CONST without a prior LOAD has no evidence"
 * blocker without inventing anything. The word 0x7e0002ff is
 * v_mov_b32 v0, literal, and the captured form-B load kernel — already
 * executed many times on this device — uses exactly that word to build a
 * byte offset. What is new is the program *shape*: a literal feeding a store
 * with no buffer load anywhere, which is what this client puts on the GPU.
 *
 * Also covers the store side of a general compiler: the same literal written
 * to several different offsets and to either binding.
 */
#include "sgpu_program.h"
#include "sgpu_submit_multi.h"
#include "sgpu_xir_prog.h"
#include <errno.h>
#include <inttypes.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { WORDS = SGPU_ADD_PROGRAM_BYTES / 4 };
enum { RES_A = 0, RES_B = 1, RES_COUNT = 2 };

static uint32_t program[WORDS];
static unsigned passed, failed;

static const struct sgpu_xirp_profile profile = {
    .store_byte_offset = true, .second_descriptor = true, .const_value = true,
};

static struct sgpu_xirp_bindings two_bindings(void)
{
    struct sgpu_xirp_bindings b;
    memset(&b, 0, sizeof(b));
    b.resource[0].binding = 0;
    b.resource[0].bytes = SGPU_XIRP_PROFILE_RESOURCE_BYTES;
    b.resource[1].binding = 1;
    b.resource[1].bytes = SGPU_XIRP_PROFILE_RESOURCE_BYTES;
    b.count = 2;
    return b;
}

static int build_const(const char *name, uint32_t value, uint32_t binding, uint32_t offset)
{
    struct sgpu_xirp_bindings bindings = two_bindings();
    struct sgpu_xirp_program xir;
    int rc = sgpu_xirp_build_const(value, 0, binding, offset, &xir);
    if (rc) { printf("case=%s stage=build rc=%d\n", name, rc); return rc; }
    memset(program, 0xa5, sizeof(program));
    rc = sgpu_xirp_encode_profile(&xir, &bindings, &profile, program, sizeof(program));
    if (rc) { printf("case=%s stage=encode rc=%d\n", name, rc); return rc; }
    printf("case=%s words", name);
    for (unsigned i = 0; i < 14; i++) printf(" %08x", program[i]);
    printf("\n");
    return 0;
}

static bool healthy(const struct sgpu_submit_multi_result *r, int rc)
{
    return !rc && r->cs.called && !r->cs.raw && !r->cs.error && r->wait.called &&
           !r->wait.raw && !r->wait.error && !r->wait_status && r->fence_completed &&
           r->readback_valid && !r->bad_guards && r->after.state_valid &&
           !r->after.hangs && !r->after.reset && !r->after.flags &&
           !r->after.state2_flags && !r->after.fault_count;
}

static void fail_closed(void)
{
    struct sgpu_xirp_bindings bindings = two_bindings();
    struct sgpu_xirp_program xir;
    static uint32_t scratch[WORDS];
    const struct sgpu_xirp_profile partial = {.store_byte_offset = true,
                                              .second_descriptor = true};
    unsigned bad = 0;
    if (sgpu_xirp_build_const(0x1234u, 0, 1, 64, &xir)) { failed++; return; }
    if (sgpu_xirp_encode_profile(&xir, &bindings, &partial, scratch, sizeof(scratch)) != -ENOTSUP)
        bad++;
    if (sgpu_xirp_encode_bindings(&xir, &bindings, scratch, sizeof(scratch)) != -ENOTSUP)
        bad++;
    printf("const_fail_closed=%s violations=%u checks=2\n", bad ? "FAIL" : "PASS", bad);
    if (bad) failed++; else passed++;
}

int main(int argc, char **argv)
{
    setvbuf(stdout, NULL, _IONBF, 0);
    if (argc != 2) return 2;
    errno = 0;
    char *end = NULL;
    unsigned long parsed = strtoul(argv[1], &end, 0);
    if (errno || !end || *end || parsed > UINT32_MAX) return 2;
    const uint32_t seed = (uint32_t)parsed;

    fail_closed();
    if (build_const("bootstrap", seed, 1, 64)) return 1;

    struct sgpu_submit_multi_request request = {
        .program = program, .program_bytes = sizeof(program),
        .program_va = 0x100240000ull, .descriptor_va = 0x100050000ull,
        .resource_count = RES_COUNT, .slot_count = 2,
        .slot_resource = {RES_A, RES_B}, .log = stdout,
    };
    static const uint64_t vas[RES_COUNT] = {0x300080000ull, 0x300180000ull};
    for (unsigned i = 0; i < RES_COUNT; i++) {
        request.resource[i].va = vas[i];
        request.resource[i].bytes = SGPU_SUBMIT_MULTI_RESOURCE_BYTES;
    }
    struct sgpu_submit_multi *s = NULL;
    struct sgpu_submit_multi_result result;
    int rc = sgpu_submit_multi_open(&request, &s, &result);
    printf("multi_open rc=%d\n", rc);
    if (rc) return 1;

    /* Literals the arithmetic path could never produce, written straight to
     * memory: zero, a full-width pattern, all-ones, and a value above the
     * inline-constant range. */
    static const struct { const char *name; uint32_t value; unsigned binding;
                          uint32_t offset; } cases[] = {
        {"const_zero",       0x00000000u, 1, 64},
        {"const_one",        0x00000001u, 1, 64},
        {"const_pattern",    0x12345678u, 1, 64},
        {"const_allones",    0xffffffffu, 1, 64},
        {"const_off0",       0xa5a5a5a5u, 1, 0},
        {"const_off4",       0x5a5a5a5au, 1, 4},
        {"const_off4088",    0xfeedfaceu, 1, 4088},
        {"const_binding0",   0xc0ffee00u, 0, 128},
    };
    for (unsigned k = 0; k < sizeof(cases) / sizeof(cases[0]); k++) {
        const unsigned resource = cases[k].binding == 0 ? RES_A : RES_B;
        struct sgpu_submit_multi_check check = {resource, cases[k].offset / 4,
                                                cases[k].value, false, false, 0, 0, 0};
        if (build_const(cases[k].name, cases[k].value, cases[k].binding, cases[k].offset)) {
            failed++; goto done;
        }
        if ((rc = sgpu_submit_multi_set_program(s, program, sizeof(program)))) goto done;
        rc = sgpu_submit_multi_step(s, &check, &result);
        const bool ok = healthy(&result, rc) && result.readback == cases[k].value &&
                        result.total_changed == 1;
        printf("case=%s gpu=%s rc=%d binding=%u offset=%u expected=%08x readback=%08x"
               " changed=[%u,%u] guards=%u faults=%u\n",
               cases[k].name, ok ? "PASS" : "FAIL", rc, cases[k].binding, cases[k].offset,
               cases[k].value, result.readback, result.changed_words[0],
               result.changed_words[1], result.bad_guards, result.after.fault_count);
        if (ok) passed++; else { failed++; goto done; }
    }

    /* Negative control on the new shape. */
    {
        struct sgpu_submit_multi_check check = {RES_B, 16, 0x12345678u, true, false, 0, 0, 0};
        if (build_const("control", 0x12345678u, 1, 64)) { failed++; goto done; }
        if ((rc = sgpu_submit_multi_set_program(s, program, sizeof(program)))) goto done;
        rc = sgpu_submit_multi_step(s, &check, &result);
        const bool ok = healthy(&result, rc) && result.total_changed == 0;
        printf("case=const_control gpu=%s rc=%d changed=%u\n", ok ? "PASS" : "FAIL", rc,
               result.total_changed);
        if (ok) passed++; else failed++;
    }

done:;
    int closed = sgpu_submit_multi_close(s, &result);
    printf("const_summary pass=%u fail=%u\n", passed, failed);
    if (failed || closed || !result.fd_closed) return 1;
    puts("const_gpu=PASS");
    return 0;
}
