/* Objective 2: two independent SSBOs, on the SM-S926B.
 *
 * Nothing here is a "SSBO[16] + 2" in disguise. Resource A and resource B are
 * separate GEM objects with separate handles, separate VAs, separate BO_LIST
 * entries and separate 16-byte descriptors in the table. The shader reads
 * binding 0 and writes binding 1, so a pass requires the backend to keep
 * shader identity, resource identity, binding identity, BO handle, VA,
 * descriptor and BO_LIST entry apart from each other.
 *
 * Every positive case ends in a real CS + fence + readback. The guard scan
 * covers *every* resource, so a write landing in the wrong BO fails loudly
 * instead of being missed.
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
/* A=0 load, B=1 store; C=2 and D=3 exist only as rebind targets. */
enum { RES_A = 0, RES_B = 1, RES_C = 2, RES_D = 3, RES_COUNT = 4 };
enum { SLOT_LOAD = 0, SLOT_STORE = 1 };

static uint32_t program[WORDS];
static unsigned passed, failed;

static const struct sgpu_xirp_profile profile = {
    .store_byte_offset = true, .second_descriptor = true,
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

/* Build "B[store] = A[load] (+ constant)" and report the words that will run. */
static int build(const char *name, uint32_t load_off, int constant, uint32_t store_off)
{
    struct sgpu_xirp_bindings bindings = two_bindings();
    struct sgpu_xirp_program xir;
    int rc = sgpu_xirp_build(0, 0, load_off, constant >= 0,
                             (uint32_t)(constant >= 0 ? constant : 0),
                             0, 1, store_off, &xir);
    if (rc) { printf("case=%s stage=build rc=%d\n", name, rc); return rc; }
    memset(program, 0xa5, sizeof(program));
    rc = sgpu_xirp_encode_profile(&xir, &bindings, &profile, program, sizeof(program));
    if (rc) { printf("case=%s stage=encode rc=%d\n", name, rc); return rc; }
    sgpu_xirp_dump_bindings(&xir, &bindings, stdout);
    printf("case=%s program_words", name);
    for (unsigned i = 0; i < 16; i++) printf(" %08x", program[i]);
    printf("\n");
    return 0;
}

/* Host-side fail-closed checks: an invalid binding must never reach the GPU. */
static void invalid_bindings(void)
{
    struct sgpu_xirp_bindings one, two = two_bindings();
    struct sgpu_xirp_program xir;
    static uint32_t scratch[WORDS];
    unsigned bad = 0, checks = 0;
    memset(&one, 0, sizeof(one));
    one.resource[0].bytes = SGPU_XIRP_PROFILE_RESOURCE_BYTES;
    one.count = 1;

    /* Store to binding 1 while only binding 0 is bound. */
    if (!sgpu_xirp_build(0, 0, 0, true, 1, 0, 1, 64, &xir)) {
        checks++;
        if (sgpu_xirp_encode_profile(&xir, &one, &profile, scratch, sizeof(scratch)) != -EINVAL)
            bad++;
    }
    /* Load from a binding that is in no table at all. */
    if (!sgpu_xirp_build(0, 2, 0, true, 1, 0, 1, 64, &xir)) {
        checks++;
        if (sgpu_xirp_encode_profile(&xir, &two, &profile, scratch, sizeof(scratch)) != -EINVAL)
            bad++;
    }
    /* A different descriptor set is not the same resource. */
    if (!sgpu_xirp_build(1, 0, 0, true, 1, 0, 1, 64, &xir)) {
        checks++;
        if (sgpu_xirp_encode_profile(&xir, &two, &profile, scratch, sizeof(scratch)) != -EINVAL)
            bad++;
    }
    /* Two bindings without the opt-in stay refused even with a full table. */
    if (!sgpu_xirp_build(0, 0, 0, true, 1, 0, 1, 64, &xir)) {
        checks++;
        if (sgpu_xirp_encode_bindings(&xir, &two, scratch, sizeof(scratch)) != -ENOTSUP)
            bad++;
    }
    printf("invalid_binding=%s violations=%u checks=%u\n", bad ? "FAIL" : "PASS", bad, checks);
    if (bad || checks != 4) failed++; else passed++;
}

static bool step_ok(const struct sgpu_submit_multi_result *r, int rc,
                    const struct sgpu_submit_multi_check *check)
{
    if (rc || !r->cs.called || r->cs.raw || r->cs.error) return false;
    if (!r->wait.called || r->wait.raw || r->wait.error || r->wait_status) return false;
    if (!r->fence_completed || !r->readback_valid || r->bad_guards) return false;
    if (!r->after.state_valid || !r->after.state2_valid || !r->after.faults_valid) return false;
    if (r->after.hangs || r->after.reset || r->after.flags || r->after.state2_flags ||
        r->after.fault_count) return false;
    if (check->skip_dispatch) return r->total_changed == 0;
    return r->total_changed == 1 && r->readback == check->expected;
}

static void report(const char *name, const struct sgpu_submit_multi_result *r, int rc,
                   const struct sgpu_submit_multi_check *check)
{
    const bool ok = step_ok(r, rc, check);
    printf("case=%s gpu=%s rc=%d resource=%u index=%u expected=%08x readback=%08x"
           " changed=[%u,%u,%u,%u] total=%u guards=%u control=%u faults=%u\n",
           name, ok ? "PASS" : "FAIL", rc, check->resource, check->dword_index,
           check->expected, r->readback, r->changed_words[0], r->changed_words[1],
           r->changed_words[2], r->changed_words[3], r->total_changed, r->bad_guards,
           check->skip_dispatch, r->after.fault_count);
    if (ok) passed++; else failed++;
}

/* Confirm a resource the dispatch must not have touched still reads as given. */
static void expect_word(struct sgpu_submit_multi *s, const char *name, unsigned resource,
                        uint32_t index, uint32_t want)
{
    uint32_t got = 0;
    int rc = sgpu_submit_multi_peek(s, resource, index, &got);
    const bool ok = !rc && got == want;
    printf("check=%s resource=%u index=%u got=%08x want=%08x %s\n",
           name, resource, index, got, want, ok ? "PASS" : "FAIL");
    if (ok) passed++; else failed++;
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

    invalid_bindings();

    struct sgpu_submit_multi_request request = {
        .program = program, .program_bytes = sizeof(program),
        .program_va = 0x100240000ull, .descriptor_va = 0x100050000ull,
        .resource_count = RES_COUNT, .slot_count = 2,
        .slot_resource = {RES_A, RES_B}, .log = stdout,
    };
    static const uint64_t vas[RES_COUNT] = {
        0x300080000ull, 0x300180000ull, 0x400180000ull, 0x400280000ull,
    };
    for (unsigned i = 0; i < RES_COUNT; i++) {
        request.resource[i].va = vas[i];
        request.resource[i].bytes = SGPU_SUBMIT_MULTI_RESOURCE_BYTES;
    }

    /* Gate: B[16] = A[0] + 1, two physically distinct BOs. */
    if (build("gate_b16_eq_a0_plus1", 0, 1, 64)) return 1;
    struct sgpu_submit_multi *s = NULL;
    struct sgpu_submit_multi_result result;
    int rc = sgpu_submit_multi_open(&request, &s, &result);
    printf("multi_open rc=%d handles=%u,%u,%u,%u,%u,%u,%u\n", rc,
           result.handles[0], result.handles[1], result.handles[2], result.handles[3],
           result.handles[4], result.handles[5], result.handles[6]);
    if (rc) return 1;

    uint32_t value = seed;
    struct sgpu_submit_multi_check check;

    /* 1. Gate + variant "different values in A and B". */
    rc = sgpu_submit_multi_seed(s, RES_A, 0, value);
    rc |= sgpu_submit_multi_seed(s, RES_B, 32, 0x0b0b0b0bu);
    if (rc) { printf("seed rc=%d\n", rc); goto done; }
    check = (struct sgpu_submit_multi_check){RES_B, 16, value + 1, false, false, 0, 0, 0};
    rc = sgpu_submit_multi_step(s, &check, &result);
    report("gate_b16_eq_a0_plus1", &result, rc, &check);
    expect_word(s, "A_untouched", RES_A, 0, value);
    expect_word(s, "B_other_word_untouched", RES_B, 32, 0x0b0b0b0bu);
    if (rc) goto done;

    /* 2. Negative control: same program, no dispatch, nothing may move. */
    check = (struct sgpu_submit_multi_check){RES_B, 16, value + 1, true, false, 0, 0, 0};
    rc = sgpu_submit_multi_step(s, &check, &result);
    report("control_no_dispatch", &result, rc, &check);
    if (rc) goto done;

    /* 3. Pure copy A[0] -> B[0]: no ALU, store at offset 0. */
    if (build("copy_a0_to_b0", 0, -1, 0)) { failed++; goto done; }
    if ((rc = sgpu_submit_multi_set_program(s, program, sizeof(program)))) goto done;
    value = seed ^ 0x5a5a5a5au;
    if ((rc = sgpu_submit_multi_seed(s, RES_A, 0, value))) goto done;
    check = (struct sgpu_submit_multi_check){RES_B, 0, value, false, false, 0, 0, 0};
    rc = sgpu_submit_multi_step(s, &check, &result);
    report("copy_a0_to_b0", &result, rc, &check);
    if (rc) goto done;

    /* 4. A[0] + 1 -> B[0]. */
    if (build("a0_plus1_to_b0", 0, 1, 0)) { failed++; goto done; }
    if ((rc = sgpu_submit_multi_set_program(s, program, sizeof(program)))) goto done;
    value = seed + 0x1111u;
    if ((rc = sgpu_submit_multi_seed(s, RES_A, 0, value))) goto done;
    check = (struct sgpu_submit_multi_check){RES_B, 0, value + 1, false, false, 0, 0, 0};
    rc = sgpu_submit_multi_step(s, &check, &result);
    report("a0_plus1_to_b0", &result, rc, &check);
    if (rc) goto done;

    /* 5. A[0] + 2 -> B[16]. */
    if (build("a0_plus2_to_b16", 0, 2, 64)) { failed++; goto done; }
    if ((rc = sgpu_submit_multi_set_program(s, program, sizeof(program)))) goto done;
    value = seed + 0x2222u;
    if ((rc = sgpu_submit_multi_seed(s, RES_A, 0, value))) goto done;
    check = (struct sgpu_submit_multi_check){RES_B, 16, value + 2, false, false, 0, 0, 0};
    rc = sgpu_submit_multi_step(s, &check, &result);
    report("a0_plus2_to_b16", &result, rc, &check);
    if (rc) goto done;

    /* 6. Load away from offset 0, to show the load offset is not implied. */
    if (build("a4_plus1_to_b16", 4, 1, 64)) { failed++; goto done; }
    if ((rc = sgpu_submit_multi_set_program(s, program, sizeof(program)))) goto done;
    value = seed + 0x3333u;
    if ((rc = sgpu_submit_multi_seed(s, RES_A, 1, value))) goto done;
    check = (struct sgpu_submit_multi_check){RES_B, 16, value + 1, false, false, 0, 0, 0};
    rc = sgpu_submit_multi_step(s, &check, &result);
    report("a4_plus1_to_b16", &result, rc, &check);
    if (rc) goto done;

    /* 7. uint32 wrap across two resources. */
    if ((rc = sgpu_submit_multi_seed(s, RES_A, 1, 0xffffffffu))) goto done;
    check = (struct sgpu_submit_multi_check){RES_B, 16, 0u, false, false, 0, 0, 0};
    rc = sgpu_submit_multi_step(s, &check, &result);
    report("wrap_two_resources", &result, rc, &check);
    if (rc) goto done;

    /* 8. Rebind the load resource A -> C, same shader, B still the target. */
    if (build("rebind_load_to_c", 0, 1, 64)) { failed++; goto done; }
    if ((rc = sgpu_submit_multi_set_program(s, program, sizeof(program)))) goto done;
    if ((rc = sgpu_submit_multi_bind(s, SLOT_LOAD, RES_C))) goto done;
    value = seed + 0x4444u;
    if ((rc = sgpu_submit_multi_seed(s, RES_C, 0, value))) goto done;
    check = (struct sgpu_submit_multi_check){RES_B, 16, value + 1, false, false, 0, 0, 0};
    rc = sgpu_submit_multi_step(s, &check, &result);
    report("rebind_load_to_c", &result, rc, &check);
    if (rc) goto done;

    /* 9. Rebind the store resource B -> D, load still C. */
    if ((rc = sgpu_submit_multi_bind(s, SLOT_STORE, RES_D))) goto done;
    value = seed + 0x5555u;
    if ((rc = sgpu_submit_multi_seed(s, RES_C, 0, value))) goto done;
    check = (struct sgpu_submit_multi_check){RES_D, 16, value + 1, false, false, 0, 0, 0};
    rc = sgpu_submit_multi_step(s, &check, &result);
    report("rebind_store_to_d", &result, rc, &check);
    expect_word(s, "B_kept_previous", RES_B, 16, seed + 0x4444u + 1);
    if (rc) goto done;

    /* 10. Rebind both back to A and B. */
    if ((rc = sgpu_submit_multi_bind(s, SLOT_LOAD, RES_A))) goto done;
    if ((rc = sgpu_submit_multi_bind(s, SLOT_STORE, RES_B))) goto done;
    value = seed + 0x6666u;
    if ((rc = sgpu_submit_multi_seed(s, RES_A, 0, value))) goto done;
    check = (struct sgpu_submit_multi_check){RES_B, 16, value + 1, false, false, 0, 0, 0};
    rc = sgpu_submit_multi_step(s, &check, &result);
    report("rebind_both_back", &result, rc, &check);
    expect_word(s, "D_kept_previous", RES_D, 16, seed + 0x5555u + 1);

done:;
    int closed = sgpu_submit_multi_close(s, &result);
    printf("multi_close rc=%d closed=%u deferred=%u\n", closed, result.fd_closed,
           result.retirement_deferred);
    printf("two_ssbo_summary pass=%u fail=%u\n", passed, failed);
    if (failed || rc || closed || !result.fd_closed) return 1;
    puts("two_ssbo_gpu=PASS");
    return 0;
}
