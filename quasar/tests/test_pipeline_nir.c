#include "sgpu_pipeline.h"
#include "sgpu_nir.h"
#include "sgpu_program.h"
#include <errno.h>
#include <stdio.h>
#include <string.h>

static int read_spirv(const char *path, uint32_t *words, size_t *bytes)
{
    FILE *f=fopen(path,"rb");
    if (!f) return 1;
    *bytes=fread(words,1,65536,f);
    bool bad=ferror(f) || fgetc(f)!=EOF;
    return fclose(f) || bad;
}

int main(int argc, char **argv)
{
    if (argc!=3) return 2;
    uint32_t words[16384], rejected_words[16384];
    size_t bytes, rejected_bytes;
    if (read_spirv(argv[1],words,&bytes) ||
        read_spirv(argv[2],rejected_words,&rejected_bytes)) return 1;
    struct sgpu_xir_resource resource={.bytes=65536};
    struct sgpu_pipeline *live=NULL, *legacy=NULL, *borrowed=NULL, *p=NULL;
    if (sgpu_pipeline_create_nir(words,bytes,&resource,&live,NULL) ||
        sgpu_pipeline_create(words,bytes,&legacy)) return 1;
    uint32_t actual[16385], expected[16385];
    memset(actual,0xa5,sizeof(actual)); memset(expected,0xa5,sizeof(expected));
    if (sgpu_pipeline_copy_program(live,actual,sizeof(actual)) ||
        sgpu_pipeline_copy_program(legacy,expected,sizeof(expected)) ||
        memcmp(actual,expected,sizeof(actual))) return 1;
    sgpu_pipeline_destroy(legacy);
    /* RADV already owns canonical NIR. Prove the direct, borrowed-NIR seam
     * produces the same pipeline without consuming or destroying that NIR. */
    struct nir_shader *nir=NULL;
    if (sgpu_nir_frontend(words,bytes,&nir,NULL) || !nir ||
        sgpu_pipeline_create_nir_shader(nir,&resource,&borrowed,NULL) || !borrowed)
        return 1;
    memset(actual,0xa5,sizeof(actual));
    if (sgpu_pipeline_copy_program(borrowed,actual,sizeof(actual)) ||
        memcmp(actual,expected,sizeof(actual))) return 1;
    sgpu_pipeline_destroy(borrowed);
    /* This is the minimal source set linked into the RADV shadow hook. It must
     * preserve caller NIR and destination on rejection. */
    uint32_t bridged[SGPU_ADD_PROGRAM_BYTES/4+1];
    for (unsigned n=0;n<2;n++) {
        memset(bridged,0xa5,sizeof(bridged));
        if (sgpu_nir_compile_program(nir,&resource,bridged,sizeof(bridged),NULL) ||
            memcmp(bridged,expected,SGPU_ADD_PROGRAM_BYTES) ||
            bridged[SGPU_ADD_PROGRAM_BYTES/4]!=0xa5a5a5a5) return 1;
    }
    borrowed=NULL;
    if (sgpu_pipeline_create_nir_shader(nir,&resource,&borrowed,NULL) || !borrowed)
        return 1;
    sgpu_pipeline_destroy(borrowed);
    /* A live CPU pipeline must survive repeated NIR singleton init/decref,
     * successful compilation, and post-frontend lowering failures. */
    for (unsigned n=0;n<16;n++) {
        if (sgpu_pipeline_create_nir(words,bytes,&resource,&p,NULL) || !p) return 1;
        sgpu_pipeline_destroy(p);
        p=live; /* Failure must clear only the output pointer, not the object. */
        if (sgpu_pipeline_create_nir(rejected_words,rejected_bytes,&resource,&p,NULL)!=-ENOTSUP || p)
            return 1;
    }
    for (unsigned n=0;n<3;n++) {
        struct sgpu_xir_resource bad={.set=n==0,.binding=n==1,.bytes=n==2 ? 131072:65536};
        p=live;
        if (sgpu_pipeline_create_nir(words,bytes,&bad,&p,NULL)!=-ENOTSUP || p) return 1;
        p=live;
        if (sgpu_pipeline_create_nir_shader(nir,&bad,&p,NULL)!=-ENOTSUP || p) return 1;
        memset(bridged,0xa5,sizeof(bridged));
        if (sgpu_nir_compile_program(nir,&bad,bridged,sizeof(bridged),NULL)!=-ENOTSUP)
            return 1;
        for (unsigned i=0;i<sizeof(bridged)/sizeof(bridged[0]);i++)
            if (bridged[i]!=0xa5a5a5a5) return 1;
    }
    p=live;
    if (sgpu_pipeline_create_nir_shader(NULL,&resource,&p,NULL)!=-EINVAL || p) return 1;
    sgpu_nir_destroy(nir);
    p=live;
    if (sgpu_pipeline_create_nir(NULL,bytes,&resource,&p,NULL)!=-EINVAL || p ||
        sgpu_pipeline_create_nir(words,19,&resource,&p,NULL)!=-EINVAL || p ||
        sgpu_pipeline_create_nir(words,bytes,NULL,&p,NULL)!=-EINVAL || p ||
        sgpu_pipeline_create_nir(words,bytes,&resource,NULL,NULL)!=-EINVAL) return 1;
    memset(words,0xa5,sizeof(words)); memset(&resource,0xa5,sizeof(resource));
    if (sgpu_pipeline_copy_program(live,actual,sizeof(actual)) ||
        memcmp(actual,expected,sizeof(actual))) return 1;
    memset(actual,0xa5,sizeof(actual));
    if (sgpu_pipeline_copy_program(live,actual,65535)!=-EINVAL) return 1;
    for (unsigned n=0;n<16385;n++) if (actual[n]!=0xa5a5a5a5) return 1;
    struct sgpu_shader_ir info;
    if (sgpu_pipeline_get_shader_ir(live,&info) || info.add_constant!=66 ||
        info.output_index!=16 || info.input_kind!=SGPU_SHADER_INPUT_PUSH) return 1;
    sgpu_pipeline_destroy(live);
    sgpu_pipeline_destroy(NULL);
    puts("nir_constructor_test=PASS repeated_success=16 repeated_lower_reject=16 legacy_bytes_equal=1 borrowed_mesa_nir=2 direct_program_bridge=2 ownership_preserved=1 source_overwritten=1 short_export_unchanged=1 resource_reject=3 gpu_tested=0");
    return 0;
}
