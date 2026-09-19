#ifndef SGPU_SUBMIT_MULTI_H
#define SGPU_SUBMIT_MULTI_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include "sgpu_submit.h"

/* Multi-resource submission. Additive: the legacy single-output path in
 * sgpu_submit.c is untouched and keeps every one of its regressions.
 *
 * The model here is the one Vulkan actually uses. Each data resource is its
 * own GEM object with its own VA and its own BO_LIST entry. A descriptor
 * table BO holds one 16-byte buffer descriptor per slot, slot i at byte
 * i*16, and the shader resolves a binding through that table. Shader
 * identity, resource identity, binding identity, BO handle, VA, descriptor
 * and BO_LIST entry are therefore all separately observable, which is the
 * point of the two-SSBO gate.
 *
 * Blocking and single-threaded, like the legacy path. Close is mandatory,
 * including on error; a failed GPU step poisons the session.
 */

#define SGPU_SUBMIT_MULTI_MAX_RESOURCES 4u
#define SGPU_SUBMIT_MULTI_MAX_SLOTS 2u
#define SGPU_SUBMIT_MULTI_RESOURCE_BYTES 65536u

struct sgpu_submit_multi_resource {
    uint64_t va;    /* distinct per resource; validated against the device max */
    uint32_t bytes; /* SGPU_SUBMIT_MULTI_RESOURCE_BYTES */
};

struct sgpu_submit_multi_request {
    const uint32_t *program; /* borrowed for the call; copied into the BO */
    size_t program_bytes;
    uint64_t program_va, descriptor_va;
    struct sgpu_submit_multi_resource resource[SGPU_SUBMIT_MULTI_MAX_RESOURCES];
    unsigned resource_count;
    /* Descriptor slot i initially points at data resource slot_resource[i]. */
    unsigned slot_resource[SGPU_SUBMIT_MULTI_MAX_SLOTS];
    unsigned slot_count;
    FILE *log; /* required; caller owns it and it must outlive the session */
};

/* What a single dispatch is expected to do. Exactly one dword in exactly one
 * resource may change; everything else in every resource is a guard. */
struct sgpu_submit_multi_check {
    unsigned resource;    /* index into request.resource */
    uint32_t dword_index; /* the only dword allowed to change */
    uint32_t expected;
    bool skip_dispatch;   /* negative control: nothing may change anywhere */
    /* When several invocations write the same address the winner is not
     * defined, so the expectation is a closed range [expected, expected_max]
     * instead of a single value. Off by default. */
    bool range;
    uint32_t expected_max;
    /* When many lanes each write their own slot, one dword is not the whole
     * story. allowed_words widens the guard window to that many consecutive
     * dwords starting at dword_index, and expect_changed says how many of
     * them must actually have moved. Both default to the historical single
     * word when left at zero, so existing callers are unaffected. Values
     * inside the window are the caller's to verify with _peek(). */
    uint32_t allowed_words;
    uint32_t expect_changed;
};

struct sgpu_submit_multi_result {
    int status;
    uint32_t context, bo_list;
    uint32_t handles[SGPU_SUBMIT_MULTI_MAX_RESOURCES + 3];
    unsigned handle_count;
    uint64_t seqno, wait_status;
    struct sgpu_ioctl_result cs, wait;
    struct sgpu_context_result before, after;
    bool prepared, fence_completed, readback_valid, fd_closed, retirement_deferred;
    uint32_t readback;
    /* Per-resource observation, so "which BO moved" is answerable. */
    uint32_t changed_words[SGPU_SUBMIT_MULTI_MAX_RESOURCES];
    uint32_t total_changed, bad_guards;
};

/* Opaque session handle; the caller never sees the GPU resources directly. */
struct sgpu_submit_multi;

/* Creates fd/context/BOs/VA/BO_LIST, uploads program and descriptor table,
 * fills every data resource with the guard sentinel. No CS. */
int sgpu_submit_multi_open(const struct sgpu_submit_multi_request *request,
                           struct sgpu_submit_multi **out,
                           struct sgpu_submit_multi_result *result);

/* Re-upload the program into the existing program BO. Resources, descriptor
 * table, context and BO_LIST are untouched: this is a program rebind. */
int sgpu_submit_multi_set_program(struct sgpu_submit_multi *session,
                                  const uint32_t *program, size_t bytes);

/* Point descriptor slot at a different data resource. The BO_LIST and every
 * BO stay live: this is a resource rebind, observable as a descriptor and VA
 * change with the same shader. */
int sgpu_submit_multi_bind(struct sgpu_submit_multi *session, unsigned slot,
                           unsigned resource);

/* Set COMPUTE_NUM_THREAD_X/Y/Z and the DISPATCH_DIRECT dimensions for the
 * following steps. Everything before 2026-09-19 ran at 1x1x1 / 1x1x1; open()
 * starts there and asserts that its own IB builder reproduces the proven IB
 * word for word at those dimensions. */
int sgpu_submit_multi_set_geometry(struct sgpu_submit_multi *session,
                                   const uint32_t local_size[3],
                                   const uint32_t grid[3]);

/* Write one dword into a data resource before the next dispatch. Counted as
 * a CPU write, so it is folded into the baseline rather than the result. */
int sgpu_submit_multi_seed(struct sgpu_submit_multi *session, unsigned resource,
                           uint32_t dword_index, uint32_t value);

/* Read one dword back without dispatching, for cross-checking a resource
 * that the dispatch was not supposed to touch. */
int sgpu_submit_multi_peek(const struct sgpu_submit_multi *session, unsigned resource,
                           uint32_t dword_index, uint32_t *out);

int sgpu_submit_multi_step(struct sgpu_submit_multi *session,
                           const struct sgpu_submit_multi_check *check,
                           struct sgpu_submit_multi_result *result);

/* Consumes the session and preserves result->status. */
int sgpu_submit_multi_close(struct sgpu_submit_multi *session,
                            struct sgpu_submit_multi_result *result);
#endif
