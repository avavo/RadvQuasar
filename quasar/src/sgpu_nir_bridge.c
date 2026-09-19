#include "sgpu_nir.h"
#include "sgpu_program.h"
#include "sgpu_xir.h"
#include <errno.h>
#include <stdlib.h>
#include <string.h>

int sgpu_nir_compile_program(struct nir_shader *nir,
                             const struct sgpu_xir_resource *resource,
                             uint32_t *destination, size_t bytes, FILE *log)
{
    if (!nir || !resource || !destination || bytes < SGPU_ADD_PROGRAM_BYTES)
        return -EINVAL;
    if (resource->set || resource->binding || resource->bytes != 65536)
        return -ENOTSUP;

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
            fprintf(log, "radv_nir_bridge rc=0 bytes=%u gpu_opened=0 nir_owned_by_caller=1\n",
                    SGPU_ADD_PROGRAM_BYTES);
    }
    free(program);
    return rc;
}
