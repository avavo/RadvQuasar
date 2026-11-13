# WoW64 submit cost on Quasar: Far Cry 2 (SM-S721B, 6-7 November 2026)

Phone: Galaxy S24 FE SM-S721B (Xclipse 940, 8 GB, Android 16, Linux 6.1). App: WinXclipse b16,
Container-1 (Proton 9.0 arm64ec, DXVK 1.10.3, FEX, Wrapper-Default, resource type auto). The
driver was picked per session with `debug.winxclipse.driver`; the container was not changed.
No full logcat is published; only the `QUASAR_WOW64` trace lines were kept. Change:
[wow64-submit-resident-20261106](../../../../quasar/radv-integration/wow64-submit-resident-20261106/README.md).

## Far Cry 2, taxi intro, 90 s window (same scene/protocol as the WinXclipse perf research)

Same build ("Quasar-WoW64-Fix5-S721B", `vulkan.quasar.so` sha256 B2899D0B...) on both sides; only
`debug.quasar.submit_resident` changes (3 = fix, 0 = previous behaviour). `debug.quasar.wow64trace=1`
on both sides. Phone on the charger (power numbers invalid). Runs a/b alternated ON, OFF, ON, OFF, ON on
6 November; OFF c ran on 7 November after the phone came back.

| run | FPS | 1% low | p99 ms | >2.5x median /min | >50 ms /min | GPU busy | dxvk-submit CPU % (usr/sys) | CS ioctl us | handles / CS |
|---|---|---|---|---|---|---|---|---|---|
| ON a | 62.6 | 37.7 | 23.6 | 1.8 | 0.0 | 70% | 9.3 (3.2/6.2) | 85 | 9.9 |
| OFF a | 6.1 | 3.9 | 244.3 | 0.0 | 364 | 5% | 98.4 (0.5/97.8) | 23236 | 1807 |
| ON b | 61.1 | 35.4 | 24.7 | 0.6 | 0.0 | 64% | 9.3 (3.2/6.1) | 86 | 9.9 |
| OFF b | 6.1 | 3.9 | 245.8 | 0.0 | 367 | 8% | 97.4 (0.4/97.0) | 23643 | 1807 |
| ON c | 61.2 | 33.5 | 26.1 | 0.0 | 0.0 | 65% | 9.1 (3.2/6.0) | 86 | 9.9 |
| OFF c | 5.4 | 3.5 | 277.5 | 0.0 | 322 | 4% | 98.2 (0.5/97.7) | 25249 | 1799 |

ON (n=3): 61.6 FPS mean, 1% low 35.5, p99 24.8 ms. OFF (n=3): 5.9 FPS, 1% low 3.8, p99 256 ms. About
10x, far outside the run-to-run spread (ON 61.1-62.6, OFF 5.4-6.1). The earlier measurements were Samsung driver 37-54 FPS and Quasar MemDiag 6-8 FPS.
Rendering was correct in the intro, and the ON screenshots show the trees. No fatal signal and no
DEVICE_LOST appeared in any run. lmkd reclaimed other background apps on both sides, at the same
game PSS (~1.35 GB).

Trace, OFF: 1787 of the 1807 handles per CS were userptr BOs (host-pointer imports, 383 MiB). Each
CS ioctl took 20-23 ms, almost all of it thread CPU (11-13 us per handle), at 50 CS/s. No opaque-fd
exports existed (0 BOs), so the wrapper's placed-memory path is not what this Wine uses.

## Earlier builds and rejected variants (same scene)

| build / variant | FPS | 1% low | p99 ms | >2.5x median /min | note |
|---|---|---|---|---|---|
| first trace build, fix off | 7.7 | 4.5 | 200.3 | 0 | 1799 handles/CS, ioctl 19.5 ms |
| Fix2: userptr resident + full re-list every 1 s | 61.0 | 21.1 | 43.7 | 58.8 | the re-list submit took ~31 ms once a second |
| Fix5 + `debug.quasar.hide_host_memory=1` | 0 | - | - | - | VK_EXT_external_memory_host hidden: the game never leaves its splash screen (winevulkan has no fallback) |

## Native probe (`quasar/tools/vk-wow64-submit-probe.c`, N allocations of 256 KiB, CPU time per vkQueueSubmit)

| mode | N | fix off | fix on |
|---|---|---|---|
| wrapper (opaque fd + mmap MAP_FIXED) | 500 | 560 us | 24 us |
| wrapper | 2000 | 1293 us | 27 us |
| host (VK_EXT_external_memory_host, like winevulkan) | 500 | 3210 us | 53 us |
| host | 2000 | 10880 us | 123 us (incl. Fix2's 1/s re-list) |
| plain (64-bit style) | 2000 | 12.5 us | - |

GPU and CPU data checks through the allocations passed in every case, including fix on (65-72
allocations checked per run). Re-list study, host N=2000: a full re-list every second costs 100-120 ms
per re-list; spread slices cost ~0.3 ms per submission; no periodic re-list costs 130-150 us per
submission. That is why Fix5 re-lists only after idle gaps.

## Stability

- The three Fix5 sessions in the table above (launch, menus, ~100 s of the intro, ~6 min each) and one
  Fix2 session ran without DEVICE_LOST, fatal signals or visible corruption.
- The WinXclipse performance agent ran Fix5 for 6 more FC2 sessions of ~4.5 min each (menus included,
  2026-11-08 17:34, its PROGRESS.md) with no DEVICE_LOST, hang or corruption in logcat or screenshots,
  at 59.6-61.8 FPS (1% low 26-36, p99 24-32 ms). The same agent also ran FC2 on Fix5 with DXVK 2.3.1 and
  2.6.2 (gplasync), and trees and foliage rendered correctly.
- On 2026-11-12 the same agent ran a further FC2 session on Fix5, 2-3 min including a 120 s intro capture,
  at 62-77 FPS with no fault (its runs/clk2_fc2_F5). That capture also showed that in game the SoC caps
  every CPU policy at 1536 MHz and the GPU at 450 MHz (a power budget, not a thermal threshold).
- **Release build, 2026-11-13** (Quasar-WoW64-Fix5-Release-S721B, on battery, `submit_resident=3`, trace on).
  The 330 s window ran after ~1.5 min of launch, menus and loading.
  - Logcat confirmed the driver id and `submit_resident=3 (prop)`.
  - Frames were counted for the first 255 s: 60.3 FPS, 1% low 26.5, p50 16.2 ms, p99 32.0 ms, 7 frames
    over 50 ms (1.6/min) and 1 over 100 ms (max 196 ms).
  - From second 256 the per-second FPS is 0. The final screenshot (17:42) shows the Android launcher,
    so the user had left the app. In the background the game kept submitting: trace windows continued
    at ioctl ~65 us. It was not a loading window and not a hang.
  - The logcat error grep found no fatal signal, DEVICE_LOST or fault. SKIN peaked at 41.3 C.
    HUD power averaged 4.31 W on battery, including the background tail.
  - Trace over the run: 480 CS/s, 9.4 handles per CS, CS ioctl 84 us average (max 4.7 ms),
    1490 userptr BOs (392 MiB) kept out of the lists, 2 re-lists after gaps.
  - Counting the launch, this is about 6 min of uninterrupted fix-on play. A full 330 s window was not
    completed.

## Safety of skipping the per-CS userptr check (sgpu kernel, Linux 6.1.157)

- The userptr pages are pinned with `FOLL_LONGTERM` when the BO is created (`amdgpu_ttm_tt_set_userptr`,
  amdgpu_ttm.c:1158-1205) and unpinned only when the BO dies (amdgpu_ttm.c:1436-1443). There is no MMU
  notifier. The per-CS step (amdgpu_cs.c:588-651) re-pins, compares and unpins; that is the 20 ms.
- An unlisted BO therefore always points at pages it still owns: no use-after-free, no foreign-memory
  writes. Migration, compaction, reclaim, KSM, khugepaged and fork cannot move pinned pages on 6.1.
  Userptr TTs are `TTM_TT_FLAG_EXTERNAL` (amdgpu_ttm.c:1056), so TTM swapout and sgpu_swap skip them.
- Only an application that unmaps or remaps the range while the memory object is alive would see stale
  GPU data, until the next re-list. `VK_EXT_external_memory_host` forbids that.
- GTT eviction would need the GTT manager (min(max(8 GiB, VRAM), RAM), amdgpu_ttm.c:1659-1664) to run out
  first. The 940 fd-import policy since 0017 has the same exposure.

## Builds

| package | build | vulkan.quasar.so sha256 | zip sha256 |
|---|---|---|---|
| Quasar-WoW64-Fix5-S721B (all measurements above) | debugoptimized (profile default, memory log on) | B2899D0B4A53136AD518CC0B0DED36E9836F4D480BB193CFE1B60E63E4619261 | 7E5D0C273D43B08770F416BB23DD48DEB438459F9FABC7D8EAD9DE19343BC0E7 |
| Quasar-WoW64-Fix5-Release-S721B (FC2 255 s run on 2026-11-13, see Stability) | profile variant `release`: buildtype release, `RADV_XCLIPSE_MEM_LOG_DEFAULT=0` | 0EB2DAE4E6E3D4B34E1AB2BCA2A39BC4F46032A38274F3E29376FA6B04A8A952 | 47444E21CBA9C72460FAF3E7B3450853D1009E2EC7BAF11D6672E0D7098BB1A8 |

The code is the same in both. The release build was compiled after a comment-only edit in
radv_physical_device.c.

## Not done yet (the phone was taken by the user several times)

- A complete 330 s window. The best so far is 255 s on the release build (see Stability), cut short when
  the user left the app.
- Dice Crawler (64-bit) once per side.
- L1 scenes (fix on vs off), ABI/P6 compute matrices, vk_ahb_probe.
- AIO-Graphics-Test-32bit.
