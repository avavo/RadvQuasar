/*
 * Android Dynamic Performance Framework (ADPF) hints from the driver.
 *
 * Copyright 2026 Quasar
 * SPDX-License-Identifier: MIT
 *
 * Under an emulator (Winlator/Wine + FEX) the game's critical threads run translated x86 code and
 * block on each other; Android's governors and Samsung's Game Optimizing Service only see low,
 * bursty load and keep the CPUs (and the threads' cluster placement) low. A native game tells the
 * platform its frame budget through APerformanceHint; this does the same on the game's behalf:
 *
 *   - one hint session holding the process's busiest threads (re-picked every second from
 *     /proc/self/task, off the submit path, plus the presenting thread);
 *   - the target is the frame budget (default 1/30 s), the reported actual duration is the measured
 *     interval between frames, so a late frame asks for more CPU and an on-time frame stops asking.
 *
 * Frames are the platform's present boundary (QueueSignalReleaseImageANDROID) or, under a layered
 * WSI such as the Winlator Wrapper (Mesa WSI on top of this ICD), the empty fence-signalling
 * vkQueueSubmit2 that wsi_common_queue_present issues once per present.
 *
 * libandroid.so is dlopen()ed: nothing is linked, and every failure (no library, no service, the
 * session refused) turns the feature off for the process with one status line.
 *
 *   RADV_XCLIPSE_ADPF=0      / debug.radv_xclipse_adpf=0      off (default on)
 *   RADV_XCLIPSE_ADPF_FPS=N  / debug.radv_xclipse_adpf_fps=N  frame budget in fps (10..144, default 30)
 */

#ifndef VK_XCLIPSE_ADPF_H
#define VK_XCLIPSE_ADPF_H

#ifdef __cplusplus
extern "C" {
#endif

/* One call per presented frame, from the presenting thread. Cheap when disabled or unavailable. */
void vk_xclipse_adpf_frame(void);
void vk_xclipse_adpf_acquire(void);
void vk_xclipse_adpf_release(void);
/* Explicit sessions take ownership; inferred session resumes on a fresh device lifecycle. */
void vk_xclipse_adpf_disable_inferred(void);

#ifdef __cplusplus
}
#endif

#endif /* VK_XCLIPSE_ADPF_H */
