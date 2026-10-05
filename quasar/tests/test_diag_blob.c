#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include "quasar_diag.h"

int main(void)
{
   const uint32_t payload[] = {0xc0017600, 0x219, 0x12345678};
   if (!quasar_diag_enabled())
      return 2;
   quasar_diag_record("blob.control", "gpu_submitted=0");
   quasar_diag_lifetime("bo.control gpu_submitted=0");
   errno = EDOM;
   if (!quasar_diag_blob("control", payload, sizeof(payload)) || errno != EDOM)
      return 1;
   quasar_diag_checkpoint("control.no_gpu");
   if (errno != EDOM)
      return 1;
   printf("diag_blob_control=PASS bytes=%zu errno_preserved=1 gpu_submitted=0\n", sizeof(payload));
   return 0;
}
