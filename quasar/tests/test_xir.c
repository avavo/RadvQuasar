#include "sgpu_xir.h"
#include "sgpu_program.h"
#include <stdio.h>
#include <string.h>

static const struct sgpu_xir_resource binding={.bytes=65536};
static unsigned positives, negatives;
static int compare(struct sgpu_shader_ir semantic)
{
    struct sgpu_xir ir;
    uint32_t actual[16385], expected[16385];
    memset(actual,0xa5,sizeof(actual));memset(expected,0xa5,sizeof(expected));
    if (sgpu_xir_lower(&semantic,&ir) || ir.load.byte_offset!=semantic.input_index*4 ||
        ir.store.byte_offset!=64 || ir.scalar_bytes!=4) return 1;
    int rc=semantic.input_kind==SGPU_SHADER_INPUT_SSBO0 && semantic.input_index==16 ?
        sgpu_program_emit_ssbo_inplace_add1(expected,sizeof(expected)) : semantic.input_kind==SGPU_SHADER_INPUT_SSBO0 ?
        sgpu_program_emit_ssbo_add_index(expected,sizeof(expected),semantic.add_constant,semantic.input_index) :
        sgpu_program_emit_add(expected,sizeof(expected),semantic.add_constant);
    if (rc || sgpu_xir_emit(&ir,&binding,actual,sizeof(actual)) || memcmp(actual,expected,sizeof(actual))) return 1;
    positives++;
    return 0;
}
static int reject_emit(struct sgpu_xir ir, struct sgpu_xir_resource resource)
{
    uint32_t actual[16385], saved[16385];
    memset(actual,0xa5,sizeof(actual));memcpy(saved,actual,sizeof(actual));
    if (!sgpu_xir_emit(&ir,&resource,actual,sizeof(actual)) || memcmp(actual,saved,sizeof(actual))) return 1;
    negatives++;
    return 0;
}
static int reject_lower(struct sgpu_shader_ir semantic)
{
    struct sgpu_xir actual,saved;
    memset(&actual,0xa5,sizeof(actual));memcpy(&saved,&actual,sizeof(actual));
    if (!sgpu_xir_lower(&semantic,&actual) || memcmp(&actual,&saved,sizeof(actual))) return 1;
    negatives++;
    return 0;
}
int main(void)
{
    struct sgpu_shader_ir semantic={.add_constant=1,.output_index=16,.local_size={1,1,1},
        .input_kind=SGPU_SHADER_INPUT_SSBO0};
    const uint32_t indices[]={0,1,2,4,16,63,64,1023,1024,1025};
    for (unsigned n=0;n<sizeof(indices)/sizeof(indices[0]);n++) {
        semantic.input_index=indices[n];
        if (compare(semantic)) return 1;
    }
    semantic.input_index=0;semantic.add_constant=2;
    if (compare(semantic)) return 1;
    semantic.input_kind=SGPU_SHADER_INPUT_PUSH;
    const uint32_t constants[]={1,2,64,65,66,0x12345678,UINT32_MAX};
    for (unsigned n=0;n<sizeof(constants)/sizeof(constants[0]);n++) {
        semantic.add_constant=constants[n];
        if (compare(semantic)) return 1;
    }
    semantic=(struct sgpu_shader_ir){.add_constant=1,.output_index=16,.local_size={1,1,1},
        .input_kind=SGPU_SHADER_INPUT_SSBO0,.input_index=1024};
    struct sgpu_xir ir;
    if (sgpu_xir_lower(&semantic,&ir)) return 1;
    for (unsigned n=0;n<17;n++) {
        struct sgpu_xir bad=ir;
        struct sgpu_xir_resource resource=binding;
        switch(n) {
        case 0: bad.input=(enum sgpu_xir_input)99; break;
        case 1: bad.scalar_bytes=8; break;
        case 2: bad.store.set=1; break;
        case 3: bad.store.binding=1; break;
        case 4: bad.store.byte_offset=68; break;
        case 5: bad.load.set=1; break;
        case 6: bad.load.binding=1; break;
        case 7: bad.load.byte_offset=3; break;
        case 8: bad.load.byte_offset=12; break;
        case 9: bad.load.byte_offset=0x20000; break;
        case 10: bad.load.byte_offset=UINT32_MAX; break;
        case 11: bad.add_constant=2; break;
        case 12: resource.set=1; break;
        case 13: resource.binding=1; break;
        case 14: resource.bytes=63; break;
        case 15: resource.bytes=131072; break;
        default: resource.bytes=0; break;
        }
        if (reject_emit(bad,resource)) return 1;
    }
    for (unsigned n=0;n<8;n++) {
        struct sgpu_shader_ir bad=semantic;
        switch(n) {
        case 0: bad.local_size[0]=2; break;
        case 1: bad.output_index=17; break;
        case 2: bad.input_index=UINT32_MAX; break;
        case 3: bad.input_index=1026; break;
        case 4: bad.input_index=32768; break;
        case 5: bad.input_kind=(enum sgpu_shader_input)99; break;
        case 6: bad.add_constant=3; break;
        default: bad.input_kind=SGPU_SHADER_INPUT_PUSH; break;
        }
        if (reject_lower(bad)) return 1;
    }
    uint32_t actual[16385],saved[16385];
    memset(actual,0xa5,sizeof(actual));memcpy(saved,actual,sizeof(actual));
    if (!sgpu_xir_emit(NULL,&binding,actual,sizeof(actual)) ||
        !sgpu_xir_emit(&ir,NULL,actual,sizeof(actual)) ||
        !sgpu_xir_emit(&ir,&binding,NULL,sizeof(actual)) ||
        !sgpu_xir_emit(&ir,&binding,actual,65535) || memcmp(actual,saved,sizeof(actual)) ||
        !sgpu_xir_lower(NULL,&ir) || !sgpu_xir_lower(&semantic,NULL)) return 1;
    negatives+=6;
    printf("xir_unit=PASS positives=%u negatives=%u exact_programs=1 trailing_guards=1 rejected_unchanged=1 gpu_tested=0\n",positives,negatives);
    return 0;
}
