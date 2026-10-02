# Cuphead 0020 hang + visual investigation / 0021 candidate

2026-10-02, SM-S926B / Xclipse 940, Android 16, ADB `RQCWC05E23D`, no root.
Mesa `26.3.0-devel`, exact base `e1f3f372c4a661cd0e71a0cdafc4d469d56ecf35`.
Times below are device local time, UTC−03. No game force-stop/relaunch,
configuration switch or cache removal by this investigation.

## Update after delivery: 0021 also TESTED / FAIL

User tested the new package and reported no improvement, possibly an earlier
freeze. Confirmed installed SO hash exactly equals the tested 0021 artifact;
launcher PID15000, game PID16215, same Proton/DXVK/auto+BCn3 in captured header.

| Time | 0021 latest captured evidence |
| --- | --- |
| 17:13:22.815 | Launch header |
| 17:14:28.469/487 | Two launcher GFX fences unsignaled in 3000 ms |
| 17:14:28.491 | acquireFence also blocked on the second GFX fence |
| 17:14:30.717 | First of five DXVK DEVICE_LOST messages, then idle failure |
| Read-only snapshots after loss | GTO213→214, GPF0; process alive/sleeping, 87 BOs, 2,494,865,408 bytes all populated |

**67.902 s header→loss**, versus108.859 s in 0020: about41 s earlier in this
launch. Confirms the user's timing observation from launch; not a controlled
gameplay duration or proof that 0021 causally worsened stability. Visual
corruption not fixed by user report. Process remains alive; DXVK reports
failed submissions/idle after device loss. Without the recorder, no claim of
zero further kernel submissions is made. This does not demonstrate a CPU crash/OOM.
No native GPU probes were running during this launch. No logcat clear or
game/config/cache manipulation during read-only capture.

[0021 session summary](capture0021/launch-summary.json),
[GFX fence evidence](capture0021/fence-excerpt.log),
[DXVK loss](capture0021/dxvk-loss-excerpt.log),
[installed hash](capture0021/installed-so-sha256.txt),
[kernel snapshot](capture0021/kernel-snapshot.txt),
[private log hashes](capture0021/capture-manifest.json).
**0021 native regressions remain PASS; Cuphead visual/gameplay FAIL**, GTA0021
NOT TESTED. No recorder in this production build; stuck CS/guilty job remains
UNKNOWN. Do not present 0021 as a game fix or ask to repeat this same build
as an untested candidate.

## Latest actual game failure: 0020 TESTED / FAIL

Ludashi `com.ludashi.benchmark`: launcher PID21215, Cuphead PID21888.
Maps identify `Quasar-v0.2.0-0020/vulkan.quasar.so`, installed SO SHA256
`2f9f3b196235139c897cd78e7ff9d00cb264cf907128d8650ab6e39f7286ab2b`.
Wrapper and BCn layer mapped. Proton `11.0-2-arm64ec-1`, DXVK
`v2.3-1-gplasync`, D3D11 actual feature level `11_1`, auto / BCn=3 / info.

| Time | Captured evidence | Limit |
| --- | --- | --- |
| 16:34:55.495 | Cuphead launch log header | Not gameplay start |
| Before loss | [Screenshot](capture/cuphead0020.png): colored vertical/checkered corruption; controls remain clear | HUD value is not a verified FPS measurement |
| 16:36:42.145 | Launcher EGL fence205 did not signal in 3000 ms; `drm_sched-gfx_0.0.01019309-7313`, timeline GFX, status0 | Does not identify the original stuck GPU job |
| 16:36:44.267 | Another process also reports an unsignaled GFX fence | Does not prove that process caused the hang |
| 16:36:44.348 | Access denied to `vendor.mesa.vk.abort.on.device.loss` | Debug property lookup during loss, not primary cause established |
| 16:36:44.354 | First DXVK `VK_ERROR_DEVICE_LOST`; five messages, then idle failure | 108.859 s from header, not measured playable time |
| Captured after loss | Global GTO 212→213, GPF=0 | No page fault recorded; not a general exclusion of memory bugs |

Shell snapshot at 16:37:23: game has 1 context / 94 BOs / 2,595,823,616 bytes,
all populated; VmRSS330088 kB, VmSwap391800 kB, sleeping. GPU bytes are high
but not proof of a leak/OOM; process VmSwap is not GPU swap. There is no
`QUASAR_DIAG` recorder in production0020, so stuck CS, imports/dependencies,
BO lifetime and kernel guilty context cannot be reconstructed from this log.
`NO_DIAG_MARKERS` is expected here, not evidence that the driver did no work.

User reports pre-0020 recovered briefly while 0020 no longer recovers. The
older avail variants also changed materialization and omitted the original
device-loss guard; this is **not a one-variable VOPD comparison**. Difference
in recovery behavior is real by report, cause **INFERRED / OPEN**.

[Scoped fence excerpt](capture/fence-excerpt.log),
[DXVK failure excerpt](capture/dxvk-loss-excerpt.log),
[launch summary](capture/launch-summary.json),
[private source hashes](capture/capture-manifest.json).
Full all-buffer logcat (52 MB), full environment and process snapshots stay
in ignored local outputs; no full private log/environment published.
The later rotating-buffer capture lost the launch header; this report uses
the earlier complete stall capture, not absence of a later header as evidence.

## Visual hypotheses and new layout coverage

No global DCC/tiling/cache policy changed. CPU oracle for RGBA patterns,
finite fence waits, padded transfer buffers, nonzero image-binding offsets,
linear `VkSubresourceLayout.rowPitch`, RT→sample/readback, shared mixed-format
linear/optimal images with alignment and bufferImageGranularity respected.
Sizes 64×64, 257×129, 640×480, 1280×720, 1920×1080; coverage varies by case.
Readback buffers have both-end guards. No overlapping image aliases.

| Backend | Direct ICD | Installed Wrapper + explicit BCn | AHB t3/t4, four sizes, three frames |
| --- | --- | --- | --- |
| Samsung | 89 readbacks PASS | 89 PASS | 40 checks PASS |
| Quasar0020 | 89 PASS | 89 PASS | 40 PASS |
| Quasar0021 | 89 PASS | 89 PASS | 40 PASS |

Total **534 readbacks**, wrong=0, guard_violations=0, skipped=0; **120 AHB
checks**, no failures, linear rowPitch equals gralloc stride. GTO213/GPF0
unchanged in every case. These tests do **not** reproduce the game artifact
and do not cover real game shaders, arbitrary formats/mips, all BCn blocks,
persistent cached textures or game resource lifetime.

Wrapper harness uses `loader:<libvulkan.so>` and actual installed loader,
Wrapper and BCn libraries. Custom test ICDs are copied to a fresh app-owned
directory, not selected/installed in launcher settings. Initial harness
attempts failed before GPU submission: loader-entry mismatch and imagefs
OpenSSL3 shadowing system BoringSSL (`OpenSSL_add_all_algorithms` unresolved).
Final runner preloads system libcrypto only for the probe process; all six
complete matrices above were run with the corrected harness. Native app-dir
hooks are used in the harness; game's imagefs hook location differs.

ENV has `WRAPPER_USE_BCN_CACHE=1`. Installed binary disassembly of
`decompress_bcn_format` shows a file cache around CPU decompression, including
fread length validation. Cache hit, bad texture file or use in the compute
layer path were **not demonstrated**; no cache deletion or cache fix claimed.
Mesa cache UUID incorporates function/build identity in this build; do not
assume old shaders survived merely because the shader cache is enabled.
Captured `DXVKCONFIG=...` is not `DXVK_CONFIG`; it does not prove a setting
was parsed or descriptor buffers disabled. No game configuration altered.

## 0021 source correction and measured regression

RADV already supplies `no_delay_alu` for Xclipse GFX11 ISA, but ACO interface
ignored it in both delay passes. 0021 guards `insert_delay_alu` and
`combine_delay_alu`. JimVulkan `a541db3` has the guards; source comparison is
the basis, not assuming AMD ISA or transplanting 530/920 memory policy.
Two lines changed, no extra knobs or diagnostic addon.

Same robust_texel shader dump: textual `s_delay_alu` occurrences **3→0**,
0020 and 0021 both execute PASS. Counts can include IR/disassembly copies.
Not proof that delay instructions were the visual/hang cause on this GPU.

- P7.2 compute: seven cases × default/wave64 = **14 PASS**, wrong/guards=0.
- ABI: **9 PASS / 3 UNSUPPORTED / 0 FAIL**, including ACO control and 8×8×1.
- P6: **35 PASS / 2 UNSUPPORTED / 0 FAIL**, ALU/multiple VGPRs/CFG-flattened.
- Graphics: **220/220 byte-identical to 0019**, diff=0, missing=0; the
  inherited runner's filenames say `diag3` but this is the addon-free 0021 SO.
- Triangle3/3, opaque/native DMA, original AHB14/14 PASS.
- Image-memory four rounds / 256 MiB resident / padded transfer+sampling PASS;
  allocations released, no wrong pixels/guards or new GPU timeout observed.
- Full native/Wrapper layout and AHB matrices above PASS on the same 0021 SO.
- Transform feedback known FAIL, **not rerun**. XFB-resume remains untested.

Counters stayed GTO213/GPF0 in regressions. No game was open during GPU
probes; initial probe attempt refused while `[Cuphead.exe]` was present.
Subsequent runners check full COMM before each case and stop on error-counter
changes; processes bounded 30–45 s. AHB runner now rejects any nonzero exit.

Replay **21 patches / 104 paths PASS**, [final manifest](replay-final.json).
Build Ninja PASS, NDK29/API34; probe strict `-Wall -Wextra -Werror` PASS.
20 targeted host tests PASS (layout7, VOPD verifier6, game-summary7), three
runner shell syntax checks, PowerShell parser and tracked diff check PASS.
This is not a claim the entire historical host suite ran.

## Artifact and reproduction

ID **Quasar-v0.2.1-0021**, production0001–0021, **without** diag3/4,
WAIT_AVAILABLE, UF0 or a logger fix. ELF64/AArch64, build ID
`753b6abe9e71369841c9f84333460d39e6c674fa`, 18,261,544 bytes.
SO SHA256 `c0c53efc3cad6fc66fee6cf40fa16190ff27e0caae4aa1187e452019f8a3050e`.
ZIP **AMD_RADV_Quasar_v0.2.1.zip**, 4,387,440 bytes, only root meta.json/SO,
SHA256 `9ea1717fec4b76186f7bf290bcb70f9c73b6eac442b076f1b6b34800272524da`.
Delivered to PC Downloads and `/sdcard/Download`, SHA matches. 0.2.0 preserved.
No driver automatically selected in Ludashi. [Artifact manifest](artifact-manifest.json).

Build probe: `quasar/scripts/build-image-layout-probe.ps1 -Output <fresh>`.
Staged Android directory needs probe/SPVs/runners. Run
`sh run-image-layout-device.sh <dir> <absolute-ICD|system> <fresh-label>`.
For Wrapper use app-owned directory via `run-as`, PREFIX=imagefs/usr and
NATIVE_LIBRARY_DIR=installed hooks, then
`sh run-wrapper-image-layout-device.sh <dir> <absolute-ICD|stock> <fresh-label>`.
Verify pulled logs with `verify-image-layout.py <logs> <fresh.json> [--wrapper]`.
AHB runner uses existing ahb-probe at the explicit path in its script.
All output directories fresh; never run concurrently with games or rerun XFB.

The planned user test above was completed after delivery: **Cuphead0021
TESTED / FAIL**, as recorded at the top. Do not repeat 0021 as an untested fix.
Cause of corruption and GPU hang **OPEN**. A recorder-enabled companion or
equivalent per-job capture is still required for CS-level
attribution; this production build cannot supply it retroactively.

Canonical and mirror paths refer to the same junction; docs/code aligned.
No new commit/push in this round; existing user changes preserved.
