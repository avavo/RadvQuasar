# WoW64 submit cost on Quasar: Far Cry 2 (SM-S721B, 6 Nov - 6 Dec 2026)

Phone: Galaxy S24 FE SM-S721B (Xclipse 940, 8 GB, Android 16, Linux 6.1). App: WinXclipse b16,
Container-1 (Proton 9.0 arm64ec, DXVK 1.10.3, FEX, Wrapper-Default, resource type auto). The
driver was picked per session with `debug.winxclipse.driver`; the container was not changed.
No full logcat is published; only the `QUASAR_WOW64` trace lines were kept. Change:
[wow64-submit-resident-20261106](../../../../quasar/radv-integration/wow64-submit-resident-20261106/README.md).

## Fix6 (2026-12-06): external review fixes and full phone validation

Changes over Fix5:

- **Default is now `submit_resident=2`** (userptr only). Bit 0 (opaque-fd exports) was on in Fix5 but
  is not safe: those GEM_CREATE BOs are on the sgpu swap list (`sgpu_swap_add_bo`,
  amdgpu_gem.c:376), and only a CS that lists them would re-validate them after a swap-out. Bit 0 is
  now off and documented as diagnostic only. FC2 has no opaque-fd exports (0 in every trace), so the
  FC2 numbers below are not affected by this.
- **Userptr is outside sgpu swap:** confirmed in the source. The userptr ioctl never calls
  `sgpu_swap_add_bo` (amdgpu_gem.c:468-512), and `sgpu_bo_swapout` skips `TTM_TT_FLAG_EXTERNAL`
  (sgpu_swap.c:172-173, 186-187), which userptr TTs carry (amdgpu_ttm.c:1056).
- **Timestamp race fixed:** the clock is read under the refresh lock and the differences are
  clamped, so two racing submissions can no longer underflow the gap and force a spurious full
  re-list. The re-list counter is updated atomically.
- **First-CS inclusion added:** every new resident BO is listed in the next submission (a `fresh`
  list). Mappings that `amdgpu_gem_va_update_vm` deferred because the VM was not ready
  (amdgpu_gem.c:677) then get their PTEs written.
- **SIGKILL/teardown: the risk is real for every BO on this kernel, so it is not specific to the
  fix.** sgpu's CS attaches no job fence to any BO or PD reservation (amdgpu_cs.c:1385-1436,
  amdgpu_gem.c:1021-1036). Jobs keep no BO-list reference (amdgpu_cs.c:760-781). There is no
  `.flush` (amdgpu_drv.c:1137-1148). `drm_gem_release` runs before `postclose`/`ctx_mgr_fini`
  (drm_file.c:276/284, amdgpu_kms.c:1163). The PTE clear on GEM close syncs only to the PD
  reservation, which holds no CS fences (amdgpu_gem.c:229-247, amdgpu_vm.c:1611-1641). So listed and
  unlisted BOs (and 0017's fd imports) are equally exposed. User space cannot fix it for a SIGKILLed
  process; it needs a kernel change. The 10x kill -9 stress test ran on Fix6 (see below) with 0 GPU
  faults or hangs and clean recovery.
- `debug.quasar.hide_host_memory` was removed (diagnostic only; it breaks 32-bit games).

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
| host (Fix6 Release, `submit_resident=2`, 3000 submits) | 2000 | 12755 us (plain) / 11487 us (touch) | 103.2 us (plain) / 117.1 us (touch) |
| plain (64-bit style) | 2000 | 12.5 us | - |

GPU and CPU data checks through the allocations passed in every case, including fix on (65-72
allocations checked per run; Fix6 `bad_allocations=0`, `checked=65`). On Fix6, `plain_submit_max_us`
was 25.6 ms (the first CS listing all 2000 `fresh` BOs), while `touch_submit_max_us` afterwards was
1.5 ms — confirming the `fresh` first-CS list works as designed. Re-list study, host N=2000: a full
re-list every second costs 100-120 ms per re-list; spread slices cost ~0.3 ms per submission; no
periodic re-list costs 130-150 us per submission. That is why Fix5/Fix6 re-list only after idle gaps.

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
- **Fix6 Release build, 2026-12-06** (`Quasar-WoW64-Fix6-Release-S721B`, on battery, default
  `submit_resident=2`, trace on):
  - **Far Cry 2 full 330 s stability window (`q7_fc2_long`):** 21213 frames over 340.5 s uninterrupted
    at **62.3 FPS** (1% low 26.5, p50 15.5 ms, p95 24.1 ms, p99 34.0 ms, max 95.4 ms, **0 frames over
    100 ms**, 8 frames over 50 ms = 1.4/min). HUD power averaged **4.75 W** on battery (SKIN 39.7 ->
    40.1 C, AP 51.0 -> 47.8 C, BAT 37.5 -> 39.4 C). `dxvk-submit` took 9.3% CPU (3.2 usr / 6.1 sys).
    Trace over the gameplay windows: 452 CS/s, **9.4 handles/CS**, CS ioctl **88.5 us average** (max
    4.13 ms), up to 1658 `userptr_res` BOs (1481 / 392 MiB at end), 2 re-lists after gaps, 0 ENOMEM
    retries, 0 faults.
  - **Dice Crawler 64-bit control (`q7_dice_on` vs `q7_dice_off`, 90 s each, on battery):**
    - ON (`submit_resident=2`): **60.2 FPS**, 1% low 46.9, p50 16.6 ms, p99 20.1 ms, 0 hitches > 50 ms,
      `dxvk-submit` 5.6%, `userptr=0`, `resident_list=0`, 3.96 W.
    - OFF (`submit_resident=0`): **60.2 FPS**, 1% low 43.4, p50 16.6 ms, p99 21.2 ms, 0 hitches > 50 ms,
      `dxvk-submit` 5.7%, 3.58 W. No regression on 64-bit.
  - **SIGKILL mid-frame teardown stress (`killstress.sh`, 10 kills total across `1334` 8/8 + `1444`
    2/2 + recovery):** Far Cry 2 was `am force-stop`ped 10 times during active submission (2012-3532 CS
    per 2 s window just before kill). Every kill dropped `gpu_busy` to 0% within 2 s with 0 surviving
    processes and **0 real GPU/crash errors** (`DEVICE_LOST=0`, `hang=0`, `SIGSEGV=0` across all 10
    logs). The 60 s recovery run (`ks_fc2_after`, 71.0 s) immediately afterwards rendered at **63.7 FPS**
    (1% low 34.9, p50 15.5 ms, p99 25.1 ms, max 65.7 ms).
  - **Regression suite on Fix6 Release (`vulkan.quasar.so` `E24C01FE...`):**
    - **L1 scenes (`wow64off` vs `wow64on`):** **220/220 byte-identical** (`compare-scenes.py`).
    - **ABI compute matrix:** `pass=9, unsupported=3, fail=0`.
    - **P6 compute matrix:** `pass=35, unsupported=2, fail=0`.
    - **AHB probe (`vk_ahb_probe`):** **22 PASS, 3 FAIL** (matches baseline: the 3 FAILs are the
      expected foreign `dmaheap` refusal x2 and non-dedicated `export AHB`; T1-T4 and T6 opaque-fd all
      PASS).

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
| Quasar-WoW64-Fix6-Release-S721B (review fixes, default 2; validated on SM-S721B 2026-12-06) | profile variant `release` | E24C01FEBA348840DE9384F71AA0B2EE4BEDE1B62434A2B5643E8DC844FB9F3C | 913BC0841BBC1D813EACA1E1E1083D01E4EED21C761FD43145BA77F9FFA2C0A8 |

Fix5 debugoptimized and Fix5 release share the same code (release was built after a comment-only edit
in `radv_physical_device.c`). Fix6 Release adds the review fixes above and is the validated PR candidate.

## Optional follow-ups (not blocking this PR)

- Test on SM-S926B and on a second 32-bit DXVK title (e.g. `AIO-Graphics-Test-32bit`).
