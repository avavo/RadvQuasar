/*
 * RE Engine loose-file checks over Android FUSE storage.
 *
 * Copyright 2026 Quasar
 * SPDX-License-Identifier: MIT
 *
 * RE Engine games (re_chunk_000.pak next to the executable) keep checking for loose overrides
 * under natives/STM/_Authoring/... and natives/STM/_Chainsaw/... When the game lives on
 * /storage/emulated (FUSE served by MediaProvider) and natives/ does not exist, every check makes
 * Wine scan the game root case-insensitively through FUSE; the game's job threads block on it and
 * RE4 Remake stayed at ~7 FPS whatever the scene. Wine skips that scan for names longer than 8.3
 * when the directory carries a ".ciopfs" marker on a FUSE mount, and Android shared storage is
 * case-insensitive already, so the marker is correct there.
 *
 * Once per process, for an RE Engine game on a FUSE mount, this creates the empty directories
 * natives/STM and the empty file natives/STM/.ciopfs if they are missing. Nothing else in the game
 * folder is touched; failures only log.
 *
 *   QUASAR_REENGINE_FUSE_FIX=0 / debug.quasar_reengine_fuse_fix=0   off (default on)
 */

#ifndef VK_XCLIPSE_REENGINE_H
#define VK_XCLIPSE_REENGINE_H

#ifdef __cplusplus
extern "C" {
#endif

void vk_xclipse_reengine_fuse_fix(void);
void vk_xclipse_reengine_app_defaults(void);

#ifdef __cplusplus
}
#endif

#endif
