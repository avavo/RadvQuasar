#define _GNU_SOURCE

#include "sgpu_backend.h"

#include <dlfcn.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

struct sgpu_backend {
    void *libdrm;
    int render_fd;
    char *render_node;
    char libdrm_error[1024];
};

static int open_render_node(const char *render_node)
{
    int fd = open(render_node, O_RDWR | O_CLOEXEC);
    if (fd >= 0)
        return fd;

    return open(render_node, O_RDONLY | O_CLOEXEC);
}

int sgpu_backend_open(struct sgpu_backend **out, const char *render_node)
{
    if (!out || !render_node)
        return -EINVAL;

    *out = NULL;

    struct sgpu_backend *backend = calloc(1, sizeof(*backend));
    if (!backend)
        return -ENOMEM;

    backend->render_fd = open_render_node(render_node);
    if (backend->render_fd < 0) {
        int err = -errno;
        free(backend);
        return err;
    }

    backend->libdrm = dlopen("/vendor/lib64/libdrm_sgpu.so", RTLD_NOW | RTLD_LOCAL);
    if (!backend->libdrm) {
        const char *error = dlerror();
        snprintf(backend->libdrm_error, sizeof(backend->libdrm_error),
                 "absolute path: %s", error ? error : "unknown loader error");
        backend->libdrm = dlopen("libdrm_sgpu.so", RTLD_NOW | RTLD_LOCAL);
        if (!backend->libdrm) {
            size_t used = strlen(backend->libdrm_error);
            error = dlerror();
            snprintf(backend->libdrm_error + used, sizeof(backend->libdrm_error) - used,
                     "; search path: %s", error ? error : "unknown loader error");
        }
    }

    backend->render_node = strdup(render_node);
    if (!backend->render_node) {
        int err = -ENOMEM;
        if (backend->libdrm)
            dlclose(backend->libdrm);
        close(backend->render_fd);
        free(backend);
        return err;
    }

    *out = backend;
    return 0;
}

void sgpu_backend_close(struct sgpu_backend *backend)
{
    if (!backend)
        return;

    if (backend->libdrm)
        dlclose(backend->libdrm);
    if (backend->render_fd >= 0)
        close(backend->render_fd);
    free(backend->render_node);
    free(backend);
}

void *sgpu_backend_symbol(struct sgpu_backend *backend, const char *name)
{
    if (!backend || !backend->libdrm || !name)
        return NULL;

    return dlsym(backend->libdrm, name);
}

int sgpu_backend_probe(struct sgpu_backend *backend, struct sgpu_device_info *out_info)
{
    if (!backend || !out_info)
        return -EINVAL;

    memset(out_info, 0, sizeof(*out_info));
    out_info->render_fd = backend->render_fd;
    out_info->libdrm_loaded = backend->libdrm != NULL;
    memcpy(out_info->libdrm_error, backend->libdrm_error, sizeof(out_info->libdrm_error));
    out_info->has_amdgpu_surface =
        sgpu_backend_symbol(backend, "amdgpu_device_initialize") != NULL &&
        sgpu_backend_symbol(backend, "amdgpu_cs_submit") != NULL;
    out_info->has_sgpu_surface =
        sgpu_backend_symbol(backend, "sgpu_bo_alloc") != NULL &&
        sgpu_backend_symbol(backend, "sgpu_cs_submit") != NULL;
    out_info->profile = xclipse_profile_for_current_device();

    return 0;
}
