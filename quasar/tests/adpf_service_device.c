/* Copyright 2026 Quasar. SPDX-License-Identifier: MIT
 * Exercises the actual automatic backend in a separate CPU-only process.
 */
#define os_time_get_nano quasar_adpf_real_time
#include "vk_xclipse_adpf.c"
#undef os_time_get_nano
#include <assert.h>
int64_t quasar_adpf_real_time(void)
{
    struct timespec time;
    clock_gettime(CLOCK_MONOTONIC, &time);
    return (int64_t)time.tv_sec * 1000000000ll + time.tv_nsec;
}
int main(void)
{
    setenv("RADV_XCLIPSE_ADPF", "1", 1);
    vk_xclipse_adpf_acquire();
    vk_xclipse_adpf_frame();
    const bool accepted = adpf_state == ADPF_ON && adpf_session != NULL;
    printf("adpf_real_session_accepted=%d local_dependency=%d\n", accepted, adpf_dependency != NULL);
    if (accepted) {
        const int report = adpf.report_actual(adpf_session, 10000000);
        printf("adpf_report_return=%d\n", report);
        assert(report == 0);
        for (unsigned i = 0; i < 4; ++i) {
            usleep(10000);
            vk_xclipse_adpf_frame();
        }
    }
    vk_xclipse_adpf_release();
    assert(!adpf_devices && !adpf_session && !adpf_library && !adpf_dependency && !adpf_worker_started);
    printf("adpf_service_device=%s gpu=none game_fps_measured=false\n", accepted ? "PASS" : "UNAVAILABLE");
    return accepted ? 0 : 1;
}
