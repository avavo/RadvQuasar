#include <assert.h>
#include <stdio.h>

#include "xclipse_profile.h"

int main(void)
{
    const struct xclipse_profile *p = xclipse_profile_xclipse940();
    assert(p != NULL);
    assert(p->vendor_id == 0x144d);
    assert(p->device_id == 0x02600200);
    assert(p->active_cu_count == 12);
    assert(p->wavefront_size == 64);
    assert(p->drm_wavefront_size == 32);
    assert(xclipse_profile_for_drm(147, 0x73a0) == p);
    assert(xclipse_profile_for_drm(147, 0x02600000) == NULL);
    assert(xclipse_profile_for_drm(0, 0x73a0) == NULL);
    assert(xclipse_profile_default_for_ids(0x144d, 0x73a0) == NULL);
    assert(xclipse_profile_is_supported(p));
    assert(xclipse_profile_default_for_ids(0x144d, 0x02600200) == p);
    assert(xclipse_profile_default_for_ids(0x144d, 0x02600000) == NULL);
    assert(xclipse_profile_default_for_ids(0xffff, 0xffff) == NULL);

    puts("profile tests: PASS");
    return 0;
}
