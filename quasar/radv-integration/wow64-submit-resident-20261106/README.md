# WoW64 submit cost: keep host-pointer memory out of the BO lists (6 November - 6 December 2026)

Base: origin/main `87f1793a0`, profile `vendored-mesa-refresh-20261102` (hashes updated,
`mesa-source.py` PASS). Patch: [0001-wow64-submit-resident.patch](0001-wow64-submit-resident.patch).
Device evidence: [SM-S721B 2026-11-06](../../../data/devices/SM-S721B/2026-11-06-wow64-submit/RESULTS.md).

## Problem

Far Cry 2 (GOG, 32-bit, DXVK 1.10.3 D3D9, Proton 9.0 arm64ec, WinXclipse) ran at 6-8 FPS on Quasar
and 37-54 FPS on the Samsung driver. Its `dxvk-submit` thread spent 99% of its time in the kernel,
~20 ms per `vkQueueSubmit`, with the GPU 3-7% busy. 64-bit DXVK games were not affected.

## Cause (measured with the trace in this patch)

- Proton 9.0's winevulkan maps every host-visible allocation of a 32-bit process below 4 GB by
  importing its own memory with `VK_EXT_external_memory_host`. RADV turns each import into a
  userptr BO. In the Far Cry 2 taxi intro there were ~1790 of them (~380 MiB).
- Mesa 27 RADV makes every application BO resident through the global BO list, so all of those
  userptr BOs went into the BO list of every CS (1796 handles per submission).
- For every userptr BO in the list, the sgpu kernel re-pins all its pages with
  `pin_user_pages_fast(FOLL_LONGTERM)`, compares them with the BO's pages and unpins them again
  (`amdgpu_cs_parser_bos`, amdgpu_cs.c:588-651), on every CS: 20.0 ms of CPU per CS ioctl
  (11 us per handle), 50 submissions per second.
- The suspected path, the Winlator wrapper's emulation of `VK_EXT_map_memory_placed` (opaque-fd
  exports + `mmap(MAP_FIXED)`), is not used by this Wine: 0 exported BOs. Bit 0 below would cover it,
  but it is off by default because it is not safe on sgpu (see below).

## Change

`RADV_XCLIPSE_SUBMIT_RESIDENT` / `debug.quasar.submit_resident` (Xclipse 940 only, bitmask,
**default 2** since Fix6, 0 = previous behaviour):

- bit 1 (on): host-pointer (userptr) BOs are kept out of the global and per-CS BO lists, like 940 fd
  imports have been since 0017 (`quasar_import_kernel_resident`).
- bit 0 (off, diagnostic only): memory exported only as OPAQUE_FD likewise. This is **not safe**.
  These are GEM_CREATE BOs, which sgpu puts on its swap list (`sgpu_swap_add_bo`,
  amdgpu_gem.c:376). A swapped-out BO is re-validated only when a CS lists it. Fix5 had this bit on
  by default; Fix6 turns it off.

Resident BOs are still listed in two cases:
- in the first submission after they are created or imported (the `fresh` list, Fix6), because the
  kernel defers the PTEs of a mapping made while the VM is not ready (`amdgpu_gem_va_update_vm`
  returns early when `!amdgpu_vm_ready`) and only writes them for BOs that a CS lists;
- all of them in the first submission after a >= 250 ms gap (loading, pause, back from the
  background).

Fix6 also reads the clock under the refresh lock and clamps the time differences. In Fix5, two racing
submissions could underflow the gap and trigger a spurious full re-list. `debug.quasar.export_refresh_ms` (default 0) can add periodic re-lists, spread over
the submissions. That is off by default: on this kernel a userptr BO that was not listed for a while
costs ~50 us to list again, so a full re-list every second stalled ~30 ms each second (FC2) and
spread slices cost ~0.3 ms per submission (probe).

Diagnostics: `debug.quasar.wow64trace=1` (logcat `QUASAR_WOW64`, every 2 s: BO-list size split by
kind, CS ioctl wall and CPU time, live BOs by kind). Fix5's `debug.quasar.hide_host_memory` was removed
in Fix6. It only served one experiment: with the extension hidden, Far Cry 2 never leaves its splash
screen, because this winevulkan has no other way to map 32-bit memory. A shipped knob that breaks
32-bit games is a trap.

Probe: `quasar/tools/vk-wow64-submit-probe.c` keeps N wrapper-style (`wrapper`), winevulkan-style
(`host`) or plain allocations alive, times `vkQueueSubmit` and checks GPU and CPU data through them.

## Why skipping the per-CS userptr check is safe on this kernel

- The BO's pages are long-term pinned when the userptr BO is created
  (`amdgpu_ttm_tt_set_userptr`, amdgpu_ttm.c:1158-1205) and only unpinned when it is destroyed
  (amdgpu_ttm.c:1436-1443). The driver has no MMU notifier. The per-CS step only compares.
- The GPU therefore always reaches pages that the BO still owns: no use-after-free and no writes into
  someone else's memory.
- On Linux 6.1 the kernel cannot move pinned pages: migration and compaction fail, reclaim does not
  unmap pinned anon-exclusive pages, KSM and khugepaged skip them, and fork copies DMA-pinned pages
  for the child.
- Userptr BOs never reach the sgpu swap list: `amdgpu_gem_userptr_ioctl` (amdgpu_gem.c:468-512) does
  not call `sgpu_swap_add_bo`; only GEM_CREATE does (amdgpu_gem.c:376). Also, `sgpu_bo_swapout` skips
  `TTM_TT_FLAG_EXTERNAL` TTs (sgpu_swap.c:172-173, 186-187), and userptr TTs get that flag in
  populate (amdgpu_ttm.c:1056).
- What is given up: if the application unmaps or remaps the range while the memory object is alive,
  the GPU keeps seeing the old pages until the next re-list. `VK_EXT_external_memory_host` forbids
  that.
- GTT eviction of an unlisted BO would need the GTT manager (sized to all of RAM,
  amdgpu_ttm.c:1659-1664) to run out first. This is the same exposure as the fd-import policy.

## Process teardown (SIGKILL) on sgpu: a general property, not specific to this change

- sgpu's CS never attaches the job fence to any BO or page-directory reservation.
  `amdgpu_cs_submit` ends with `amdgpu_backoff_reservation`, which only unlocks
  (amdgpu_cs.c:1385-1436, amdgpu_gem.c:1021-1036). There is no `ttm_eu_fence_buffer_objects` or
  `dma_resv_add_fence` in amdgpu_cs.c.
- Jobs keep no BO-list reference: `amdgpu_cs_parser_fini` drops it (amdgpu_cs.c:760-781).
- The fops have no `.flush` (amdgpu_drv.c:1137-1148). `drm_file_free` runs `drm_gem_release`
  (drm_file.c:276) before `postclose` (drm_file.c:284), where `amdgpu_ctx_mgr_fini` flushes and
  kills the scheduler entities (amdgpu_kms.c:1163).
- GEM close removes the bo_va and queues a PTE clear. The clear syncs EQ_OWNER to the root PD
  reservation (amdgpu_gem.c:229-247, amdgpu_vm.c:1611-1641), which holds no CS fences. The BO then
  goes away; userptr pages are unpinned in `amdgpu_bo_delete_mem_notify` (amdgpu_ttm.c:1436-1443).
- So on SIGKILL, ANY BO of the process can be unmapped and freed while its last jobs still run:
  listed or not, always-valid or not, imported or userptr. Listing a BO in its submissions does not
  protect it on this kernel, so keeping userptr BOs (or 0017's fd imports) out of the lists adds no
  new teardown risk. User space cannot close this hole, because a SIGKILLed process runs no code. It
  needs a kernel fix (job fences on the reservations, or a `.flush` that waits for the entities),
  which is out of scope here.
- A 10x SIGKILL mid-frame stress test (`am force-stop` during 2012-3532 CS/2 s active FC2 rendering)
  ran on Fix6 Release (2026-12-06): 10/10 clean teardowns (`gpu_busy` -> 0%, 0 surviving processes,
  0 `DEVICE_LOST`/hang/`SIGSEGV` hits), followed by a 71 s FC2 recovery run at 63.7 FPS.

## Results (SM-S721B, Far Cry 2 taxi intro, 90 s window, same build both sides)

See the device RESULTS.md for every run.

| Far Cry 2 (Fix5 build, 90 s A/B) | FPS | 1% low | p99 | dxvk-submit CPU | CS ioctl | handles/CS |
|---|---|---|---|---|---|---|
| `submit_resident=3` (fix), 3 runs | 61.1-62.6 | 33.5-37.7 | 24-26 ms | 9% | 85 us | 10 |
| `submit_resident=0` (before), 3 runs | 5.4-6.1 | 3.5-3.9 | 244-278 ms | 98% (kernel) | 23-25 ms | 1800 |

Fix6 Release validation on SM-S721B (2026-12-06, `Quasar-WoW64-Fix6-Release-S721B`, default
`submit_resident=2`, `build-vendored-mesa.ps1 -BuildVariant release`):

- **Far Cry 2 (340.5 s uninterrupted, on battery):** **62.3 FPS** (1% low 26.5, p50 15.5 ms, p99
  34.0 ms, 0 frames > 100 ms, 4.75 W, `dxvk-submit` 9.3%, 9.4 handles/CS, CS ioctl 88.5 us avg, up to
  1658 `userptr_res` BOs, 2 gap re-lists).
- **Dice Crawler (64-bit control, 90 s each):** ON (`2`) **60.2 FPS** (1% low 46.9, p99 20.1 ms,
  `userptr=0`) vs OFF (`0`) **60.2 FPS** (1% low 43.4, p99 21.2 ms) — no regression.
- **Native probe (`host`, 2000 x 256 KiB, 3000 submits):** `submit_resident=0` 12755 us (plain) /
  11487 us (touch) -> `submit_resident=2` **103.2 us** (plain) / **117.1 us** (touch), data check PASS
  (65/65, 0 errors).
- **Regression:** L1 **220/220 byte-identical** (`wow64off` vs `wow64on`), ABI **9/3/0**, P6 **35/2/0**,
  AHB probe **22 PASS / 3 FAIL** (matches baseline), SIGKILL stress **10/10** + 71 s FC2 recovery at
  **63.7 FPS**.

Status: validated on SM-S721B and ready for review (SM-S926B and a second 32-bit game remain optional
follow-ups). Default codegen is unchanged, so no shader cache revision bump is needed.
