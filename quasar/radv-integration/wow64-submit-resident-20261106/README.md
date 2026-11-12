# WoW64 submit cost: keep host-pointer memory out of the BO lists (6 November 2026)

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
  exports + `mmap(MAP_FIXED)`), is not used by this Wine: 0 exported BOs. It is covered too (bit 0)
  for Wine builds that use placed maps.

## Change

`RADV_XCLIPSE_SUBMIT_RESIDENT` / `debug.quasar.submit_resident` (Xclipse 940 only, bitmask,
default 3, 0 = previous behaviour):

- bit 1: host-pointer (userptr) BOs are kept out of the global and per-CS BO lists, like 940 fd
  imports have been since 0017 (`quasar_import_kernel_resident`);
- bit 0: memory exported only as OPAQUE_FD (not WSI, not implicitly synced) likewise. Such BOs
  cannot be `VM_ALWAYS_VALID` because the kernel refuses to export per-VM BOs.

They are all listed again on the first submission after a >= 250 ms gap (loading, pause, back from
the background). `debug.quasar.export_refresh_ms` (default 0) can add periodic re-lists, spread over
the submissions. That is off by default: on this kernel a userptr BO that was not listed for a while
costs ~50 us to list again, so a full re-list every second stalled ~30 ms each second (FC2) and
spread slices cost ~0.3 ms per submission (probe).

Diagnostics: `debug.quasar.wow64trace=1` (logcat `QUASAR_WOW64`, every 2 s: BO-list size split by
kind, CS ioctl wall and CPU time, live BOs by kind). `debug.quasar.hide_host_memory=1` hides
`VK_EXT_external_memory_host` for experiments only; with it Far Cry 2 never leaves its splash screen,
because this winevulkan has no other way to map 32-bit memory.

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
  for the child. Userptr TTs are `TTM_TT_FLAG_EXTERNAL`, which TTM swapout and sgpu_swap skip.
- What is given up: if the application unmaps or remaps the range while the memory object is alive,
  the GPU keeps seeing the old pages until the next re-list. `VK_EXT_external_memory_host` forbids
  that.
- GTT eviction of an unlisted BO would need the GTT manager (sized to all of RAM,
  amdgpu_ttm.c:1659-1664) to run out first. This is the same exposure as the fd-import policy.

## Results (SM-S721B, Far Cry 2 taxi intro, 90 s window, same build both sides)

See the device RESULTS.md for every run.

| Far Cry 2 (Fix5 build) | FPS | 1% low | p99 | dxvk-submit CPU | CS ioctl | handles/CS |
|---|---|---|---|---|---|---|
| `submit_resident=3` (fix), 3 runs | 61.1-62.6 | 33.5-37.7 | 24-26 ms | 9% | 85 us | 10 |
| `submit_resident=0` (before), 3 runs | 5.4-6.1 | 3.5-3.9 | 244-278 ms | 98% (kernel) | 23-25 ms | 1800 |

Release build: `build-vendored-mesa.ps1 -BuildVariant release` (new profile variant: buildtype release,
`RADV_XCLIPSE_MEM_LOG_DEFAULT=0`, otherwise the general defaults), packaged as
"Quasar-WoW64-Fix5-Release-S721B". All numbers above come from the debugoptimized build.

Status: not yet run: the L1/ABI/P6/AHB regression, a 5-minute stability run and the 64-bit (Dice
Crawler) control. See RESULTS.md. Default codegen is unchanged, so no shader cache revision bump is needed.
