#define _GNU_SOURCE
#include <errno.h>
#include <sgpu_drm.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/ioctl.h>

int quasar_capture_block_cs_count(void);
int quasar_capture_block_cs_ip_mask(void);

int main(void)
{
   union drm_amdgpu_cs cs = {0};
   unsetenv("SGPU_CAPTURE_BLOCK_CS");
   errno = 0;
   int raw = ioctl(-1, DRM_IOCTL_AMDGPU_CS, &cs);
   if (raw != -1 || errno != EBADF || quasar_capture_block_cs_count() != -1)
      return 1;
   setenv("SGPU_CAPTURE_BLOCK_CS", "1", 1);
   int before = quasar_capture_block_cs_count();
   errno = 0;
   raw = ioctl(-1, DRM_IOCTL_AMDGPU_CS, &cs);
   if (raw != -1 || errno != ECANCELED || quasar_capture_block_cs_count() != before + 1)
      return 1;
   struct drm_amdgpu_info info = {0};
   errno = 0;
   raw = ioctl(-1, DRM_IOCTL_AMDGPU_INFO, &info);
   if (raw != -1 || errno != EBADF || quasar_capture_block_cs_count() != before + 1)
      return 1;
   setenv("SGPU_CAPTURE_BLOCK_IP", "compute", 1);
   if (quasar_capture_block_cs_ip_mask() != (1 << AMDGPU_HW_IP_COMPUTE))
      return 1;
   struct drm_amdgpu_cs_chunk_ib ib = {.ip_type = AMDGPU_HW_IP_GFX};
   struct drm_amdgpu_cs_chunk chunk = {
      .chunk_id = AMDGPU_CHUNK_ID_IB, .length_dw = sizeof(ib) / 4,
      .chunk_data = (uintptr_t)&ib,
   };
   uint64_t chunk_ptr = (uintptr_t)&chunk;
   cs.in.num_chunks = 1;
   cs.in.chunks = (uintptr_t)&chunk_ptr;
   raw = ioctl(-1, DRM_IOCTL_AMDGPU_CS, &cs);
   if (raw != -1 || errno != EBADF || quasar_capture_block_cs_count() != before + 1)
      return 1;
   ib.ip_type = AMDGPU_HW_IP_COMPUTE;
   raw = ioctl(-1, DRM_IOCTL_AMDGPU_CS, &cs);
   if (raw != -1 || errno != ECANCELED || quasar_capture_block_cs_count() != before + 2)
      return 1;
   printf("capture_block_unit=PASS controls=5 fd=-1 gpu_submitted=0\n");
   return 0;
}
