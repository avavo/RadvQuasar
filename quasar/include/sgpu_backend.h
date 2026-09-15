#ifndef SGPU_BACKEND_H
#define SGPU_BACKEND_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "xclipse_profile.h"

#ifdef __cplusplus
extern "C" {
#endif

struct sgpu_backend;

struct sgpu_device_info {
    int render_fd;
    bool libdrm_loaded;
    bool has_amdgpu_surface;
    bool has_sgpu_surface;
    char libdrm_error[1024];
    const struct xclipse_profile *profile;
};

int sgpu_backend_open(struct sgpu_backend **out, const char *render_node);
void sgpu_backend_close(struct sgpu_backend *backend);
int sgpu_backend_probe(struct sgpu_backend *backend, struct sgpu_device_info *out_info);

void *sgpu_backend_symbol(struct sgpu_backend *backend, const char *name);

#ifdef __cplusplus
}
#endif

#endif
