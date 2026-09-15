#include "sgpu_shader.h"
#include <errno.h>
#include <stdbool.h>
#include <string.h>

/* Numeric enums are SPIR-V grammar, unrelated to the target native ISA.
 * Keep the accepted language deliberately small; reject unknown instructions. */
enum { MAX_IDS=512 };
struct id {
    const uint32_t *p;
    unsigned op, count, decorations;
    bool used;
};
enum { STRIDE=1, OFFSET=2, BLOCK=4, BUFFER=8, SET=16, BINDING=32, WORKGROUP=64 };
struct module { struct id ids[MAX_IDS]; unsigned bound; };

static const uint32_t *node(struct module *m, uint32_t id, unsigned op, unsigned count)
{
    if (!id || id>=m->bound || m->ids[id].op!=op || m->ids[id].count!=count) return NULL;
    m->ids[id].used=true;
    return m->ids[id].p;
}
static bool uint_type(struct module *m, uint32_t id)
{
    const uint32_t *p=node(m,id,21,4);
    return p && p[2]==32 && p[3]==0;
}
static bool integer_constant(struct module *m, uint32_t id, uint32_t value)
{
    const uint32_t *p=node(m,id,43,4);
    if (!p || p[3]!=value) return false;
    const uint32_t *type=node(m,p[1],21,4);
    return type && type[2]==32 && type[3]<=1;
}
static bool decoration(struct module *m, uint32_t id, unsigned flags)
{
    return id && id<m->bound && m->ids[id].decorations==flags;
}
static bool pointer(struct module *m, uint32_t id, unsigned storage, uint32_t type)
{
    const uint32_t *p=node(m,id,32,4);
    return p && p[2]==storage && p[3]==type;
}

int sgpu_shader_parse_spirv(const uint32_t *w, size_t bytes, struct sgpu_shader_ir *out)
{
    if (!w || !out || bytes<20 || bytes>65536 || bytes%4 ||
        w[0]!=0x07230203 || w[1]!=0x00010000 || w[3]<2 || w[3]>MAX_IDS || w[4]) return -EINVAL;
    struct module m={.bound=w[3]};
    const uint32_t *body[9]={0};
    const unsigned ops[]={54,248,65,61,128,65,62,253,56};
    const unsigned counts[]={5,2,5,4,5,6,3,1,1};
    unsigned step=0,capabilities=0,memory=0,entries=0,modes=0;
    uint32_t entry=0;
    bool function=false;
    for (size_t at=5;at<bytes/4;) {
        const uint32_t *p=w+at;
        unsigned count=p[0]>>16,op=p[0]&0xffff;
        if (!count || count>bytes/4-at) return -EINVAL;
        at+=count;
        if (function) {
            if (step>=9 || op!=ops[step] || count!=counts[step]) return -ENOTSUP;
            body[step++]=p;
        } else if (op==54) {
            if (count!=5) return -EINVAL;
            function=true;body[step++]=p;
        } else {
            uint32_t id=0;
            switch (op) {
            /* Debug declarations have no execution semantics. */
            case 3: case 4: case 5: case 6: continue;
            case 17:
                if (count!=2 || p[1]!=1 || capabilities++) return -ENOTSUP;
                continue;
            case 11:
                if (count!=6 || memcmp(p+2,"GLSL.std.450\0",13)) return -ENOTSUP;
                id=p[1];break;
            case 14:
                if (count!=3 || p[1]!=0 || p[2]!=1 || memory++) return -ENOTSUP;
                continue;
            case 15:
                if (count!=5 || p[1]!=5 || p[3]!=0x6e69616d || p[4] || entries++) return -ENOTSUP;
                entry=p[2];continue;
            case 16:
                if (count!=6 || p[1]!=entry || p[2]!=17 || p[3]!=1 || p[4]!=1 || p[5]!=1 || modes++) return -ENOTSUP;
                continue;
            case 71: case 72: {
                if (count<3 || !p[1] || p[1]>=m.bound) return -EINVAL;
                unsigned flag=0;
                if (op==72) {
                    if (count!=5 || p[2]!=0 || p[3]!=35 || p[4]!=0) return -ENOTSUP;
                    flag=OFFSET;
                } else if (count==3 && p[2]==2) flag=BLOCK;
                else if (count==3 && p[2]==3) flag=BUFFER;
                else if (count==4 && p[2]==6 && p[3]==4) flag=STRIDE;
                else if (count==4 && p[2]==34 && p[3]==0) flag=SET;
                else if (count==4 && p[2]==33 && p[3]==0) flag=BINDING;
                else if (count==4 && p[2]==11 && p[3]==25) flag=WORKGROUP;
                else return -ENOTSUP;
                if (m.ids[p[1]].decorations&flag) return -EINVAL;
                m.ids[p[1]].decorations|=flag;
                continue;
            }
            case 19: if(count!=2) return -EINVAL;id=p[1];break;
            case 21: case 23: case 32:
                if(count!=4) return -EINVAL;id=p[1];break;
            case 29: case 30: case 33:
                if(count!=3) return -EINVAL;id=p[1];break;
            case 43: case 59:
                if(count!=4) return -EINVAL;id=p[2];break;
            case 44:
                if(count!=6) return -EINVAL;id=p[2];break;
            default: return -ENOTSUP;
            }
            if (!id || id>=m.bound || m.ids[id].p) return -EINVAL;
            m.ids[id].p=p;m.ids[id].op=op;m.ids[id].count=count;
            continue;
        }
        /* Function result IDs: enforce uniqueness against globals and each other. */
        if (op==54 || op==65 || op==61 || op==128 || op==248) {
            uint32_t id=p[op==248 ? 1:2];
            if (!id || id>=m.bound || m.ids[id].p) return -EINVAL;
            m.ids[id].p=p;m.ids[id].op=op;m.ids[id].count=count;m.ids[id].used=true;
        }
    }
    if (step!=9 || capabilities!=1 || memory!=1 || entries!=1 || modes!=1) return -ENOTSUP;
    const uint32_t *fn=body[0],*push_access=body[2],*load=body[3],*add=body[4],*access=body[5],*store=body[6];
    const uint32_t *fn_type=node(&m,fn[4],33,3);
    if (fn[2]!=entry || fn[3] || !node(&m,fn[1],19,2) || !fn_type || fn_type[2]!=fn[1]) return -ENOTSUP;
    if (load[3]!=push_access[2] || add[3]!=load[2] || store[1]!=access[2] || store[2]!=add[2] ||
        !uint_type(&m,load[1]) || add[1]!=load[1]) return -ENOTSUP;
    uint32_t uint_id=load[1];
    const uint32_t *constant=node(&m,add[4],43,4);
    if (!constant || constant[1]!=uint_id) return -ENOTSUP;
    uint32_t addend=constant[3];
    /* Compact encodings are known for 1/2/64. A Samsung capture for
     * 0x12345678 shows the full-width literal form used by >=65. */
    if (addend!=1 && addend!=2 && addend!=64 && addend<65) return -ENOTSUP;
    const uint32_t *push=node(&m,push_access[3],59,4);
    if (!push || push[3]!=9 || !pointer(&m,push_access[1],9,uint_id) ||
        !integer_constant(&m,push_access[4],0)) return -ENOTSUP;
    const uint32_t *push_ptr=node(&m,push[1],32,4);
    if (!push_ptr || push_ptr[2]!=9) return -ENOTSUP;
    const uint32_t *push_struct=node(&m,push_ptr[3],30,3);
    if (!push_struct || push_struct[2]!=uint_id || !decoration(&m,push_ptr[3],BLOCK|OFFSET)) return -ENOTSUP;
    const uint32_t *output=node(&m,access[3],59,4);
    if (!output || output[3]!=2 || !decoration(&m,access[3],SET|BINDING) ||
        !pointer(&m,access[1],2,uint_id) || !integer_constant(&m,access[4],0) ||
        !integer_constant(&m,access[5],16)) return -ENOTSUP;
    const uint32_t *out_ptr=node(&m,output[1],32,4);
    if (!out_ptr || out_ptr[2]!=2) return -ENOTSUP;
    const uint32_t *out_struct=node(&m,out_ptr[3],30,3);
    if (!out_struct || !decoration(&m,out_ptr[3],BUFFER|OFFSET)) return -ENOTSUP;
    const uint32_t *array=node(&m,out_struct[2],29,3);
    if (!array || array[2]!=uint_id || !decoration(&m,out_struct[2],STRIDE)) return -ENOTSUP;
    /* Optional gl_WorkGroupSize constant, emitted by glslang; no extra resources. */
    unsigned workgroups=0;
    for (unsigned i=1;i<m.bound;i++) {
        if (m.ids[i].op==11 && !m.ids[i].decorations) m.ids[i].used=true;
        if (m.ids[i].decorations==WORKGROUP) {
            const uint32_t *c=node(&m,i,44,6);
            if (!c || workgroups++) return -ENOTSUP;
            const uint32_t *v=node(&m,c[1],23,4);
            if (!v || v[2]!=uint_id || v[3]!=3 || !integer_constant(&m,c[3],1) ||
                !integer_constant(&m,c[4],1) || !integer_constant(&m,c[5],1)) return -ENOTSUP;
            for (unsigned component=3;component<6;component++) {
                const uint32_t *scalar=node(&m,c[component],43,4);
                if (!scalar || scalar[1]!=uint_id) return -ENOTSUP;
            }
        }
    }
    for (unsigned i=1;i<m.bound;i++) {
        if ((m.ids[i].p || m.ids[i].decorations) && !m.ids[i].used) return -ENOTSUP;
        unsigned flags=m.ids[i].decorations;
        if (flags && flags!=WORKGROUP && i!=push_ptr[3] && i!=access[3] &&
            i!=out_ptr[3] && i!=out_struct[2]) return -ENOTSUP;
    }
    *out=(struct sgpu_shader_ir){.add_constant=addend,.output_index=16,.local_size={1,1,1}};
    return 0;
}
