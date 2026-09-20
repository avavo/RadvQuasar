/* Objective 5: dispatch geometry and the per-lane launch value, on hardware.
 *
 * Deliberately the lowest-inference experiment available. The shader stores
 * v0 without ever writing to it, so whatever wave launch puts in v0 is what
 * lands in memory. Not one new instruction encoding is introduced: the
 * program is the already proven prologue, descriptor loads, waitcnt, store
 * and endpgm, with the buffer load removed.
 *
 * Only COMPUTE_NUM_THREAD_X/Y/Z and the DISPATCH_DIRECT dimensions vary, and
 * the submit layer asserts at open() that its IB builder still reproduces the
 * proven IB word for word at 1x1x1.
 *
 * What this can establish: whether the geometry registers take effect, and
 * whether v0 differs per lane and stays inside [0, local_size_x). Which lane
 * wins a race to one address is not defined, so multi-lane cases assert a
 * range and the observed values are reported rather than asserted.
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
enum { PROBE_INDEX = 0, REPEATS = 3 };

static uint32_t program[WORDS];
static unsigned passed, failed;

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

static int build_probe(void)
{
    const struct sgpu_xirp_profile prof = {.store_byte_offset = true,
                                           .second_descriptor = true, .local_id_x = true};
    struct sgpu_xirp_bindings bindings = two_bindings();
    struct sgpu_xirp_program xir;
    int rc = sgpu_xirp_build_local_id_x(0, 1, PROBE_INDEX * 4, &xir);
    if (rc) { printf("probe stage=build rc=%d\n", rc); return rc; }
    memset(program, 0xa5, sizeof(program));
    rc = sgpu_xirp_encode_profile(&xir, &bindings, &prof, program, sizeof(program));
    if (rc) { printf("probe stage=encode rc=%d\n", rc); return rc; }
    sgpu_xirp_dump_bindings(&xir, &bindings, stdout);
    printf("probe program_words");
    for (unsigned i = 0; i < 14; i++) printf(" %08x", program[i]);
    printf("\n");
    /* The launch-value shape must stay refused without the opt-in. */
    {
        static uint32_t scratch[WORDS];
        const struct sgpu_xirp_profile partial = {.store_byte_offset = true,
                                                  .second_descriptor = true};
        int r = sgpu_xirp_encode_profile(&xir, &bindings, &partial, scratch, sizeof(scratch));
        printf("probe_fail_closed=%s rc=%d\n", r == -ENOTSUP ? "PASS" : "FAIL", r);
        if (r != -ENOTSUP) failed++; else passed++;
    }
    return 0;
}

static int build_add(uint32_t constant)
{
    const struct sgpu_xirp_profile prof = {.store_byte_offset = true,
                                           .second_descriptor = true};
    struct sgpu_xirp_bindings bindings = two_bindings();
    struct sgpu_xirp_program xir;
    int rc = sgpu_xirp_build(0, 0, 0, true, constant, 0, 1, 64, &xir);
    if (!rc) {
        memset(program, 0xa5, sizeof(program));
        rc = sgpu_xirp_encode_profile(&xir, &bindings, &prof, program, sizeof(program));
    }
    if (rc) printf("add stage rc=%d\n", rc);
    return rc;
}

static bool healthy(const struct sgpu_submit_multi_result *r, int rc)
{
    return !rc && r->cs.called && !r->cs.raw && !r->cs.error && r->wait.called &&
           !r->wait.raw && !r->wait.error && !r->wait_status && r->fence_completed &&
           r->readback_valid && !r->bad_guards && r->after.state_valid &&
           !r->after.hangs && !r->after.reset && !r->after.flags &&
           !r->after.state2_flags && !r->after.fault_count;
}

/* Run one geometry REPEATS times and report every distinct value observed. */
static void geometry_case(struct sgpu_submit_multi *s, const char *name,
                          uint32_t lx, uint32_t gx, uint32_t low, uint32_t high)
{
    const uint32_t local[3] = {lx, 1, 1}, grid[3] = {gx, 1, 1};
    uint32_t seen[REPEATS];
    unsigned distinct = 0;
    int rc = sgpu_submit_multi_set_geometry(s, local, grid);
    if (rc) { printf("case=%s stage=geometry rc=%d\n", name, rc); failed++; return; }
    for (unsigned n = 0; n < REPEATS; n++) {
        struct sgpu_submit_multi_result result;
        struct sgpu_submit_multi_check check = {RES_B, PROBE_INDEX, low, false, low != high,
                                                high, 0, 0};
        /* Force a visible write every time: park the probe word somewhere it
         * cannot already equal a valid answer. */
        rc = sgpu_submit_multi_seed(s, RES_B, PROBE_INDEX, 0xdeadbe00u + n);
        if (rc) { printf("case=%s stage=seed rc=%d\n", name, rc); failed++; return; }
        rc = sgpu_submit_multi_step(s, &check, &result);
        if (!healthy(&result, rc)) {
            printf("case=%s local=%ux1x1 grid=%ux1x1 run=%u gpu=FAIL rc=%d readback=%08x"
                   " changed=%u guards=%u faults=%u\n", name, lx, gx, n, rc, result.readback,
                   result.total_changed, result.bad_guards, result.after.fault_count);
            failed++;
            return;
        }
        seen[n] = result.readback;
        bool known = false;
        for (unsigned k = 0; k < distinct; k++) if (seen[k] == result.readback) known = true;
        if (!known) distinct++;
    }
    printf("case=%s local=%ux1x1 grid=%ux1x1 gpu=PASS accepted=[%u..%u] observed=",
           name, lx, gx, low, high);
    for (unsigned n = 0; n < REPEATS; n++) printf("%s%u", n ? "," : "", seen[n]);
    printf(" distinct=%u invocations=%u\n", distinct, lx * gx);
    passed++;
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

    if (build_probe()) return 1;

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

    /* Baseline: single invocation must give exactly 0. Anything else and the
     * rest of the matrix means nothing. */
    geometry_case(s, "single_invocation", 1, 1, 0, 0);
    /* More threads per workgroup. */
    geometry_case(s, "local_2", 2, 1, 0, 1);
    geometry_case(s, "local_4", 4, 1, 0, 3);
    geometry_case(s, "local_64", 64, 1, 0, 63);
    /* More workgroups, one thread each: every lane is lane 0. */
    geometry_case(s, "grid_2", 1, 2, 0, 0);
    geometry_case(s, "grid_4", 1, 4, 0, 0);
    /* Both. */
    geometry_case(s, "local_4_grid_4", 4, 4, 0, 3);

    /* Negative control at a non-trivial geometry: no dispatch, nothing moves. */
    {
        const uint32_t local[3] = {4, 1, 1}, grid[3] = {4, 1, 1};
        struct sgpu_submit_multi_check check = {RES_B, PROBE_INDEX, 0, true, false, 0, 0, 0};
        rc = sgpu_submit_multi_set_geometry(s, local, grid);
        if (!rc) rc = sgpu_submit_multi_step(s, &check, &result);
        const bool ok = healthy(&result, rc) && result.total_changed == 0;
        printf("case=control_no_dispatch local=4x1x1 grid=4x1x1 gpu=%s rc=%d changed=%u\n",
               ok ? "PASS" : "FAIL", rc, result.total_changed);
        if (ok) passed++; else failed++;
        if (!ok) goto done;
    }

    /* Regression: the proven arithmetic program must still behave at 1x1x1,
     * and must stay correct when many lanes compute the same value. */
    if ((rc = build_add(1))) { failed++; goto done; }
    if ((rc = sgpu_submit_multi_set_program(s, program, sizeof(program)))) goto done;
    for (unsigned n = 0; n < 2; n++) {
        const uint32_t lx = n ? 4u : 1u;
        const uint32_t local[3] = {lx, 1, 1}, grid[3] = {lx, 1, 1};
        const uint32_t value = seed + 0x100u * (n + 1u);
        struct sgpu_submit_multi_check check = {RES_B, 16, value + 1, false, false, 0, 0, 0};
        if ((rc = sgpu_submit_multi_set_geometry(s, local, grid))) goto done;
        if ((rc = sgpu_submit_multi_seed(s, RES_A, 0, value))) goto done;
        rc = sgpu_submit_multi_step(s, &check, &result);
        const bool ok = healthy(&result, rc) && result.readback == value + 1 &&
                        result.total_changed == 1;
        printf("case=add1_local%u gpu=%s rc=%d expected=%08x readback=%08x changed=%u"
               " guards=%u\n", lx, ok ? "PASS" : "FAIL", rc, value + 1, result.readback,
               result.total_changed, result.bad_guards);
        if (ok) passed++; else failed++;
        if (!ok) goto done;
    }

done:;
    int closed = sgpu_submit_multi_close(s, &result);
    printf("dispatch_summary pass=%u fail=%u\n", passed, failed);
    if (failed || closed || !result.fd_closed) return 1;
    puts("dispatch_gpu=PASS");
    return 0;
}
