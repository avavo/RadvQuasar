#include "sgpu_program.h"
#include <errno.h>
#include <string.h>

int sgpu_program_emit_ssbo_inplace_add1(uint32_t *destination, size_t bytes)
{
    int rc=sgpu_program_emit_ssbo_add_index(destination,bytes,1,0);
    if (rc) return rc;
    /* Hypothesis under test: the proven form-A byte-offset rule also supports
     * a load aliasing the subsequent scalar store. Only load offset changes. */
    destination[0x1c/4]=0xe0500040;
    return 0;
}

int sgpu_program_emit_ssbo_add(uint32_t *destination, size_t bytes, uint32_t constant)
{
    return sgpu_program_emit_ssbo_add_index(destination, bytes, constant, 0);
}

int sgpu_program_emit_ssbo_add_index(uint32_t *destination, size_t bytes,
                                   uint32_t constant, uint32_t input_index)
{
    if ((input_index > 2 && input_index != 4 && input_index != 63 && input_index != 64 &&
         input_index != 1023 && input_index != 1024 && input_index != 1025) ||
        (input_index != 0 && constant != 1)) return -EINVAL;
    return sgpu_program_emit_ssbo_add_offset(destination, bytes, constant, input_index * 4);
}

int sgpu_program_emit_ssbo_add_offset(uint32_t *destination, size_t bytes,
                                    uint32_t constant, uint32_t byte_offset)
{
    return sgpu_program_emit_ssbo_add_resource(destination,bytes,constant,byte_offset,65536);
}

int sgpu_program_emit_ssbo_add_resource(uint32_t *destination, size_t bytes,
                                      uint32_t constant, uint32_t byte_offset,
                                      uint32_t resource_bytes)
{
    /* Experimental fixed-profile rule, bounded by the resource, not ISA width.
     * 128KiB adds only the bit16 anchor and explicit predictions, NOT an
     * arbitrary interval. Reference: 2026-09-14-ab128-reference-01.
     * 256KiB additionally tests 0x20000/4/8, based on the
     * 2026-09-14-ab256-reference-01 anchor and explicit predictions.
     * Disallow aliasing the output; +2 composition only proven at offset0. */
    if ((resource_bytes!=65536 && resource_bytes!=131072 && resource_bytes!=262144) ||
        byte_offset >= resource_bytes ||
        (byte_offset > 65532 && byte_offset!=0x10000 && byte_offset!=0x10004 &&
         byte_offset!=0x10008 && byte_offset!=0x1fffc && byte_offset!=0x20000 &&
         byte_offset!=0x20004 && byte_offset!=0x20008) ||
        !destination || bytes < SGPU_ADD_PROGRAM_BYTES ||
        (byte_offset & 3) || byte_offset == 64 ||
        (constant != 1 && !(constant == 2 && byte_offset == 0))) return -EINVAL;
    /* Both complete 64KiB captures differ only at +0x28. Preserve opaque
     * observed words; do not assign AMD/Adreno opcode semantics to them.
     * Evidence: 2026-09-08-ssboread-reference-{01,02}. */
    static const uint32_t words[] = {
        0xb080400a,0xbf840003,0xbe804780,0xbe800002,
        0xf4080000,0xf8000000,0xbf89fc07,0xe0500000,
        0x80000000,0xbf8903f7,0,0xe0684040,0x80000000,0xbfb00000
    };
    /* Exact alternative from 2026-09-12-index1024-reference-01. Do not infer
     * opcode/register semantics or a generic fallback from this single point. */
    static const uint32_t index1024_words[] = {
        0xb080400a,0xbf840003,0xbe804780,0xbe800002,
        0xf4080000,0xf8000000,0x7e0002ff,0x00001000,
        0xbf89fc07,0xe0500000,0x80400000,0xbf8903f7,
        0x4a000081,0xe0684040,0x80000000,0xbfb00000
    };
    memset(destination, 0, SGPU_ADD_PROGRAM_BYTES);
    if (byte_offset >= 0x1000) {
        memcpy(destination,index1024_words,sizeof(index1024_words));
        destination[0x1c/4]=byte_offset;
        for (unsigned i=0;i<64;i++) destination[sizeof(index1024_words)/4+i]=0xbf9f0000;
    } else {
    memcpy(destination, words, sizeof(words));
    destination[0x1c/4] = 0xe0500000 | byte_offset;
    destination[0x28/4] = constant == 1 ? 0x4a000081 : 0x4a000082;
    for (unsigned i=0;i<64;i++) destination[sizeof(words)/4+i]=0xbf9f0000;
    }
    destination[0x140/4]=0x00040140;
    destination[0x144/4]=0x00100001;
    destination[0x148/4]=0;
    destination[0x14c/4]=0x0003dfac;
    return 0;
}

int sgpu_program_emit_add(uint32_t *destination, size_t bytes, uint32_t constant)
{
    uint32_t operand;
    switch (constant) {
    case 1: operand=0x80008102; break;
    case 2: operand=0x80008202; break;
    case 64: operand=0x8000c002; break;
    case 65: case 66: operand=0x8000ff02; break;
    default:
        /* A Samsung capture for 0x12345678 differs from +66 only in the
         * following full-width literal DWORD. Keep the extension bounded to
         * this already observed instruction form. */
        if (constant < 65) return -EINVAL;
        operand=0x8000ff02;
        break;
    }
    if (!destination || bytes<SGPU_ADD_PROGRAM_BYTES) return -EINVAL;
    /* Prefix and suffix were identical across the observed arithmetic kernels.
     * Preserve their words without assigning unproven ISA opcode names. */
    static const uint32_t prefix[]={0xb080400a,0xbf840003,0xbe804780};
    static const uint32_t suffix[]={
        0xbe820003,0xbe830001,0xf4080101,0xf8000000,0x7e000200,
        0xbf89fc07,0xe0684040,0x80010000,0xbfb00000
    };
    memset(destination,0,SGPU_ADD_PROGRAM_BYTES);
    unsigned n=0;
    for (unsigned i=0;i<sizeof(prefix)/sizeof(prefix[0]);i++) destination[n++]=prefix[i];
    destination[n++]=operand;
    if (constant>=65) destination[n++]=constant;
    for (unsigned i=0;i<sizeof(suffix)/sizeof(suffix[0]);i++) destination[n++]=suffix[i];
    /* Observed padding: 64 DWORDs after the last suffix word. Metadata fixed. */
    for (unsigned i=0;i<64;i++) destination[n++]=0xbf9f0000;
    destination[0x140/4]=0x00040140;
    destination[0x144/4]=0x00100001;
    destination[0x148/4]=0;
    destination[0x14c/4]=0x0003dfac;
    return 0;
}
