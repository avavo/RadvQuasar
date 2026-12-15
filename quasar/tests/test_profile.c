#include <assert.h>
#include <stdio.h>

#include "xclipse_profile.h"
#include "quasar_device_contract.h"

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
    const struct xclipse_profile *p920 = xclipse_profile_xclipse920();
    const struct xclipse_profile *p530 = xclipse_profile_xclipse530();
    assert(xclipse_profile_is_supported(p920) && xclipse_profile_is_supported(p530));
    assert(xclipse_profile_for_soc("s5e9925") == p920);
    assert(xclipse_profile_for_soc("s5e9935") == p920);
    assert(xclipse_profile_for_soc("s5e8845") == p530);
    assert(xclipse_profile_for_drm_revision(144, 0x73a0, 0x00600201) == p920);
    assert(xclipse_profile_for_drm_revision(147, 0x73a0, 0x01300100) == p530);
    assert(xclipse_profile_for_drm_revision(147, 0x73a0, 0x00600201) == NULL);
    assert(xclipse_profile_for_drm_revision(144, 0x73a0, 0x01300100) == NULL);
    assert(quasar_soc_identify(0x73a0, 0x01300100, "s5e9945") == QUASAR_SOC_530);
    assert(quasar_soc_identify(0x73a0, 0x00600201, "s5e8845") == QUASAR_SOC_920);
    assert(quasar_soc_identify(0x744c, 0, "s5e8845") == QUASAR_SOC_OTHER);

    puts("profile tests: PASS");
    return 0;
}
