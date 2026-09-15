#include "sgpu_pipeline.h"
#include "sgpu_nir.h"
#include <errno.h>

int sgpu_pipeline_create_nir(const uint32_t *spirv, size_t bytes,
                             const struct sgpu_xir_resource *resource,
                             struct sgpu_pipeline **out, FILE *dump)
{
    if (!out) return -EINVAL;
    *out=NULL;
    if (!resource) return -EINVAL;
    /* The single observed resource contract is checked before entering Mesa. */
    if (resource->set || resource->binding || resource->bytes!=65536) return -ENOTSUP;
    struct nir_shader *nir=NULL;
    int rc=sgpu_nir_frontend(spirv,bytes,&nir,dump);
    if (dump) fprintf(dump,"nir_frontend_rc=%d gpu_opened=0\n",rc);
    if (rc) return rc;
    struct sgpu_shader_ir semantic;
    rc=sgpu_nir_lower(nir,&semantic,dump);
    sgpu_nir_destroy(nir);
    if (dump) fprintf(dump,"nir_lower_rc=%d gpu_opened=0 nir_destroyed=1\n",rc);
    if (rc) return rc;
    struct sgpu_xir xir;
    rc=sgpu_xir_lower(&semantic,&xir);
    if (dump) fprintf(dump,"xir_lower_rc=%d gpu_opened=0\n",rc);
    if (rc) return rc;
    sgpu_xir_dump(&xir,resource,dump);
    rc=sgpu_pipeline_create_xir(&xir,resource,out);
    if (dump) fprintf(dump,"nir_constructor_rc=%d gpu_opened=0\n",rc);
    return rc;
}
