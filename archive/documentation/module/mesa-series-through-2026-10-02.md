# Mesa 26.3-devel Xclipse 940 + Quasar port

> Snapshot histórico arquivado em 2026-10-03. [Série vigente](../../../quasar/radv-integration/mesa-26.3-devel/README.md).

Base: official Mesa main commit
`e1f3f372c4a661cd0e71a0cdafc4d469d56ecf35`, `VERSION=26.3.0-devel`, dated
2026-09-19. This is an exact development snapshot, not a released Mesa 26.3.0
tag.

## Patch series (current: 0001–0022, ICD `0022`)

Cuphead0022 has failed; no game hang fix is proven. Separate
[diag6-hang](../../../quasar/radv-integration/mesa-26.3-devel/memsync-diag6-20261002/README.md) now captures GPU breadcrumbs,
decoded main IB and pipeline/SPIR-V/NIR/final ACO program/registers.
It serializes submissions and aborts on detected hangs: diagnostic, not a fix.
Native non-hang report controls/220 readbacks/AHB/memory passed, GTO215 stable;
Games now TESTED: user passed the previous Cuphead hang point and reports GTA SA
running on Ludashi; scoped captures show progress/no new timeout. GameNative GTA
also progressed without a hang in the capture; user finished this round. Production fix NOT PROVEN; real-hang report
path NOT TESTED. HANG also changes batching/chaining/mutex. Replay22+3/112; use
`--addon diag6-hang --production-count 22`. ZIP delivered separately.
Current external source/build restored to production22, binary unchanged.
[diag7-split](../../../quasar/radv-integration/mesa-26.3-devel/submit-batching-20261002/README.md) isolates batch1 without auto HANG:
host replay PASS only, not compiled/GPU/game tested or delivered. Both game
launchers use Wrapper; user sees visual corruption on Ludashi, not GameNative GTA.
Resource policy/cache and Proton/DXVK differ; this is not a causal A/B.
[Current evidence](../../../data/devices/SM-S926B/2026-10-02-gpu-report-12/RESULTS.md).
The next paragraphs preserve earlier snapshots.

Latest: [0022, vertex prolog descriptor formats](../../../quasar/radv-integration/mesa-26.3-devel/vertex-prolog-desc-20261002/README.md).
Both dynamic input and static input consumed by a GPL prolog now use
desc_gfx_level for the format table. Native causal A/B PASS, 220/220 preserved,
no new TDR in those controls. Later Cuphead0022 TESTED / FAIL, matching library
hash, stalled GFX fences, DEVICE_LOST and GTO214→215/GPF0; GTA0022 NOT TESTED.
The native prolog fix did not fix the Cuphead hang.
Production tree/build **0001–0022 without addons**, replay22/104, identical rebuild.
Separate [diag5-prolog](../../../quasar/radv-integration/mesa-26.3-devel/memsync-diag5-20261002/README.md): recorder/age/reset/prolog,
no avail/UF0; build/replay22+2/112 PASS, device/GPU/game NOT TESTED because ADB
disconnected before deployment. `--production-count 22 --addon diag5-prolog`
verifies that diagnostic tree. The normal verifier remains production only.

The following paragraphs preserve earlier snapshots.

Latest: [0021, honor the ACO delay capability](../../../quasar/radv-integration/mesa-26.3-devel/delay-capability-20261002/README.md).
The existing `no_delay_alu` flag now gates both delay passes. Shader emission
checked, native compute/ABI/P6/220 graphics preserved. Cuphead 0020 has now
failed with corruption and DEVICE_LOST; later Cuphead0021 also TESTED / FAIL,
fences GFX stalled before loss, GTO+1/GPF0; visual unresolved by user report. Six
layout matrices (534 readbacks) and three AHB matrices (120 checks) pass but
do not reproduce the game artifact. Production tree is **0001–0021 without
diagnostic addons**, replay 21 patches/104 files PASS. Historical diagnostic
defaults remain pinned; `--production-count 21` selects replay input only.

The following paragraph is the pre-game-test 0020 snapshot.

Latest: [0020, honor the ACO VOPD capability](../../../quasar/radv-integration/mesa-26.3-devel/vopd-capability-20261002/README.md).
Native wave32 image failures corrected, seven compute cases PASS without a
wave64 workaround; graphics 220/220, ABI/P6/AHB preserved. Games with 0020
NOT TESTED; transform feedback remains FAIL. The local external source/build
now contains production **0001–0020, without diagnostic addons**.
Historical diagnostic verification defaults stay pinned to 0019 (diag1: 0018).
`--production-count 20` selects replay input only; it does not build a ZIP or
change the historical diagnostic banner/metadata automatically.

Separate [diag2 addon](../../../quasar/radv-integration/mesa-26.3-devel/gta-diag2-20261001/README.md) / Quasar-v0.1.9-diag2:
same first-failure recorder as diag1, now on production 0019. **Not part of
this series**, not patch 0020. Replay/build/parser/ZIP PASS; diag2 GPU/game
execution NOT TESTED at delivery. Cuphead diag1 failed with a syncobj timeout.
0019 fixes a distinct, native BCn CPU crash; no game/visual fix claimed.
[Current evidence](../../../data/devices/SM-S926B/2026-10-01-cuphead-pool-06/RESULTS.md).

Apply in this order to a clean checkout of the base commit. Each folder's
README has the evidence; the "Status" column is the classification recorded
there, on the device named.

| # | File | What it does | Status |
| --- | --- | --- | --- |
| 0001 | [`0001-xclipse940-quasar.patch`](../../../quasar/radv-integration/mesa-26.3-devel/0001-xclipse940-quasar.patch) | Combined Xclipse platform/winsys/compiler port + Quasar hook (88 paths) | P5 compute PROVEN on SM-S926B |
| 0002 | [`p63-in-progress-20260922/0002-p63-ctxinit940-BREAKTHROUGH.patch`](../../../quasar/radv-integration/mesa-26.3-devel/p63-in-progress-20260922/0002-p63-ctxinit940-BREAKTHROUGH.patch) **+ copy `p63-in-progress-20260922/radv_xclipse_ctxinit_940.h` to `src/amd/vulkan/`** | 624-register context-init table (MGFX `CLEAR_STATE` is a no-op) | PROVEN (P6.3) |
| 0003 | [`p65-colorexp-fix-20260923/`](../../../quasar/radv-integration/mesa-26.3-devel/p65-colorexp-fix-20260923) | EXP bits 20+21 knob (`RADV_XCLIPSE_COLOREXP_BITS`) | **Superseded**: it forced B=0/A=1 (P6.9f); default is 0 since 0013 |
| 0004 | [`p66-descgfxlevel-fix-20260923/`](../../../quasar/radv-integration/mesa-26.3-devel/p66-descgfxlevel-fix-20260923) | Texture descriptor FORMAT/MIP placement by `desc_gfx_level` | PROVEN (P6.6) |
| 0005 | [`quasar-device-name-20260923/`](../../../quasar/radv-integration/mesa-26.3-devel/quasar-device-name-20260923) | `deviceName` = `Quasar <chip> Mesa <version>` | — |
| 0006 | [`p67-rasterizer-variability-20260923/`](../../../quasar/radv-integration/mesa-26.3-devel/p67-rasterizer-variability-20260923) | Three P6.7 diagnostic knobs, all off | Diagnostic only |
| 0007 | [`p69-cachepolicy-fix-20260924/`](../../../quasar/radv-integration/mesa-26.3-devel/p69-cachepolicy-fix-20260924) | `CB_RMI_GL2_CACHE_CONTROL` by `desc_gfx_level` (two changes) + `RADV_XCLIPSE_PS_PARTIAL_FLUSH` (off) | Value change correct; bit-position change was a regression, **undone by 0016** |
| 0008 | [`p69c-register-layout-20260927/`](../../../quasar/radv-integration/mesa-26.3-devel/p69c-register-layout-20260927) | +8 ctx-init entries: Samsung `CVC_*` block + `PA_SC_TILE_STEERING_OVERRIDE` | PROVEN on SM-S721B (cause of P6.7–P6.9 variability) |
| 0009 | same folder | Knobs `CVCINIT`, `RSRC4GS`, `RMILAYOUT` | `RSRC4GS` still off; `RMILAYOUT` default since 0016 |
| 0010 | same folder | `CVCINIT` on by default | PROVEN 50/50 on SM-S721B |
| 0011 | same folder | Graphics preamble PM4 buffer sized for the table (689-dword heap overflow since P6.3) | PROVEN (malloc_debug clean) |
| 0012 | same folder | 16-bit ABGR color exports as `32_ABGR` on the 940 | PROVEN, then refined by 0013 |
| 0013 | [`p70-level1-20260927/`](../../../quasar/radv-integration/mesa-26.3-devel/p70-level1-20260927) | Level 1: nine fixes (MGFX DB runs, alpha, NGG culling off, FP16 export 4×f32 + bit 23, VGPR banks, no FMASK, Samsung `CB_COLOR_ATTRIB`, A2C, D16 bias) + caps aligned to stock | PROVEN on SM-S721B: 210/220 scene results identical to stock |
| 0014 | [`p71-level2-20260929/0014-p71-devicelocal-gtt-heap.patch`](../../../quasar/radv-integration/mesa-26.3-devel/p71-level2-20260929/0014-p71-devicelocal-gtt-heap.patch) | GTT-only heap labelled `DEVICE_LOCAL` (WSI needed it) | PROVEN: on screen in GameNative. **Apply with `--recount`** (see below) |
| 0015 | [`p71-level2-20260929/0015-p71b-honest-bc-feature.patch`](../../../quasar/radv-integration/mesa-26.3-devel/p71-level2-20260929/0015-p71b-honest-bc-feature.patch) | `textureCompressionBC` follows `emulate_bc` (off; `RADV_XCLIPSE_BC_EMULATION=1` enables) | PROVEN: 220/220 vs p71a |
| 0016 | [`rmilayout-default-20261001/`](../../../quasar/radv-integration/mesa-26.3-devel/rmilayout-default-20261001/README.md) | `CB_RMI_GL2_CACHE_CONTROL` in the 940's layout by default (`0x00800040`, as stock); `RADV_XCLIPSE_RMILAYOUT=11` restores 0007 | PROVEN on SM-S926B: register equals stock, Level 1 220/220 vs 0015, compute unchanged |
| 0017 | [`p71f-memory-policy-20261001/`](../../../quasar/radv-integration/mesa-26.3-devel/p71f-memory-policy-20261001/README.md) | Reconstruct p71e foreign DMA_BUF / host-visible AHB policy, preserve opaque and 0016/RMILAYOUT | PROVEN API/GPU/regressions on SM-S926B; 32-bit game FPS NOT TESTED |
| 0018 | [`gta-import-va32-20261001/`](../../../quasar/radv-integration/mesa-26.3-devel/gta-import-va32-20261001/README.md) | Preserve selected 32-bit GPU VA window on FD imports on 940; reject bad high32 before mapping | PROVEN native descriptor heap; regressions preserved. GTA still FAIL with descriptorBuffer=1 and =0 |
| 0019 | [`descriptor-pool-exhaustion-20261001/`](../../../quasar/radv-integration/mesa-26.3-devel/descriptor-pool-exhaustion-20261001/README.md) | Correct pool exhaustion reporting, failure cleanup and arena size | PROVEN native pool and installed Wrapper/BCn on S926B; 220/220 vs 0018; games pending |
| 0020 | [`vopd-capability-20261002/`](../../../quasar/radv-integration/mesa-26.3-devel/vopd-capability-20261002/README.md) | Honor `has_vopd` in the ACO scheduler | PROVEN native compute/image on SM-S926B; 220/220 preserved; later Cuphead TESTED / FAIL, GTA NOT TESTED |
| 0021 | [`delay-capability-20261002/`](../../../quasar/radv-integration/mesa-26.3-devel/delay-capability-20261002/README.md) | Honor `no_delay_alu` in both ACO delay passes | Native emission/regressions PROVEN on SM-S926B; Cuphead TESTED / FAIL, GTA NOT TESTED |
| 0022 | [`vertex-prolog-desc-20261002/`](../../../quasar/radv-integration/mesa-26.3-devel/vertex-prolog-desc-20261002/README.md) | Vertex-prolog format tables by desc_gfx_level, dynamic and static/GPL paths | Native A/B PROVEN on SM-S926B, 220/220 preserved; Cuphead TESTED / FAIL without diag6 |

`p63-in-progress-20260922/0001-p63-experiments-as-found.patch` is a historical
record of an uncommitted tree, **not** part of the series: `0002` already
contains its hunks and does not apply on top of it.

PR #4 also publishes the original p71e memory-policy source in
[`p71f-memory-policy-20261001/p71e-original-source.diff`](../../../quasar/radv-integration/mesa-26.3-devel/p71f-memory-policy-20261001/p71e-original-source.diff).
Its historical "0016" label is unrelated to our RMILAYOUT patch: it targets
0001–0015 and is **reference only**, not part of the current apply sequence.
The x86 performance gain is attributed to this fix ported in 0017; the
55–60 fps measurement used p71e on SM-S721B, not the 0017 package on SM-S926B.
[Source review and evidence scope](../../../quasar/docs/p71e-source-review-20261001.md).

## How to apply

```sh
git -c advice.detachedHead=false checkout e1f3f372c4a661cd0e71a0cdafc4d469d56ecf35
D=<path-to>/quasar/radv-integration/mesa-26.3-devel
git apply $D/0001-xclipse940-quasar.patch
git apply $D/p63-in-progress-20260922/0002-p63-ctxinit940-BREAKTHROUGH.patch
cp $D/p63-in-progress-20260922/radv_xclipse_ctxinit_940.h src/amd/vulkan/
git apply $D/p65-colorexp-fix-20260923/0003-p65-colorexp-fix.patch
git apply $D/p66-descgfxlevel-fix-20260923/0004-p66-descgfxlevel-fix.patch
git apply $D/quasar-device-name-20260923/0005-quasar-device-name.patch
git apply $D/p67-rasterizer-variability-20260923/0006-p67-binning-sync-diagnostics.patch
git apply $D/p69-cachepolicy-fix-20260924/0007-p69-cachepolicy-fix.patch
for p in 0008-p69c-cvc-init 0009-p69c-register-layout-knobs 0010-p69d-cvc-init-default-on \
         0011-p69e-preamble-pm4-overflow 0012-p69f-color-export-32abgr; do
  git apply $D/p69c-register-layout-20260927/$p.patch
done
git apply $D/p70-level1-20260927/0013-p70-level1-fixes.patch
git apply --recount $D/p71-level2-20260929/0014-p71-devicelocal-gtt-heap.patch
git apply $D/p71-level2-20260929/0015-p71b-honest-bc-feature.patch
git apply $D/rmilayout-default-20261001/0016-rmilayout-default-on.patch
git apply $D/p71f-memory-policy-20261001/0017-p71f-foreign-dmabuf-policy.patch
git apply $D/gta-import-va32-20261001/0018-import-va32.patch
git apply $D/descriptor-pool-exhaustion-20261001/0019-descriptor-pool-exhaustion.patch
git apply $D/vopd-capability-20261002/0020-honor-vopd-capability.patch
git apply $D/delay-capability-20261002/0021-honor-delay-alu-capability.patch
```

Build options: those of `../../scripts/build-jim-radv-reference.ps1`, plus
`libdrm/expat/zlib:default_library=static` and `b_ndebug=true` (see
[`quasar/BUILDING.md`](../../../quasar/BUILDING.md#icd-gráfico-atual--série-00010021)).

## Verification record (2026-10-01)

Latest **0001–0019** replay: 19 patches/102 paths match the production tree.
Pool exhaustion and real fragmentation distinguished; Wrapper + explicitly
activated installed BCn: 4 rounds, 256 MiB extra, 40 correct readbacks.
0018 vs 0019 220/220, Samsung vs 0019 210/220; triangle 3/3 per ICD, AHB
14/14, opaque/native-DMA PASS. Dedicated ABI/P5/P6/P7.2 not rerun this round.
The current external cache ends in 19 + diag2, verified 19+1/107; pure
0019 outputs are separate. Cuphead/GTA on 0019/diag2 remain pending.
[0019 evidence](../../../data/devices/SM-S926B/2026-10-01-cuphead-pool-06/RESULTS.md).

Earlier **0001–0018** replay: 18 patches/100 paths match the compiled tree.
Imported descriptor heap now dispatches at three offsets, wrong=0/guards=0.
Native descriptor matrix: 13 PASS/1 SKIP; 0017 vs 0018 220/220, stock vs
0018 210/220; triangle/AHB/ABI/P6 and P7.2 profiles unchanged. GTA lost the
device with descriptor buffers both enabled and effectively disabled;
this native fix is not a demonstrated gameplay fix.
[0018 evidence](../../../data/devices/SM-S926B/2026-10-01-gta-import-va32-03/RESULTS.md).

Earlier 0001–0017 replay: all patches apply to pristine base blobs (0014 with
`--recount`), 98 paths match the compiled tree after LF/CRLF normalization.
`../../scripts/verify-mesa-series.py` performs this check. 0017 preserves
0016's graphics/compute verdicts: 220/220 vs 0016, 210/220 vs stock, ABI
9/3/0, P6 35/2/0; AHB and opaque/native-DMA transfers pass.
[P71f evidence](../../../data/devices/SM-S926B/2026-10-01-p71f-memory-fix-01/RESULTS.md).

A pristine `e1f3f372` (shallow fetch from `gitlab.freedesktop.org/mesa/mesa`,
`VERSION=26.3.0-devel`) with the commands above:

- 0001–0013 and 0015 apply with plain `git apply`; 0014 needs `--recount`;
- after 0008 the ctx-init header has the same 632 entries as
  `p69c-register-layout-20260927/radv_xclipse_ctxinit_940.h`; the only
  difference is the comment that 0010 updates (that copy is the pre-0010
  snapshot);
- `git diff --check` clean; 98 paths differ from the base.

The same day the series was **built** from that tree on this repository's
machine (832/832 ninja actions, 0 warnings) and the ICD was measured on the
SM-S926B: triangle 40/40 with the defaults, Level 1 210/220 against stock with
the same 10 differences as on the SM-S721B, compute ABI `9/3/0` and P6
`35/2/0`. So the repository alone reproduces the working driver. 0016 was
generated from that tree and checked to apply on top of 0001–0015. Results:
[`data/devices/SM-S926B/2026-10-01-p71b-confirm-01/`](../../../data/devices/SM-S926B/2026-10-01-p71b-confirm-01/RESULTS.md).

`icd_p69f`/`icd_p70n`/`icd_p71a`/`icd_p71b` themselves were built from the
working tree on the SM-S721B build machine, and the patches 0013–0015 were
generated from that tree with `../../scripts/make-patch.py`.

## Known issues

- **0017 game FPS on SM-S926B remains untested.** The p71e principal memory
  policy is ported in 0017, preserving 0016/RMILAYOUT. API/GPU tests pass;
  original p71e TestD3D x86 FPS is confirmed on SM-S721B. Actual 0017 Wrapper
  auto fallback and Wine/WoW64 FPS still need game validation. The original
  source is now available as reference, with differences documented above;
  no claim of source or binary identity.
  [Fix and evidence](../../../data/devices/SM-S926B/2026-10-01-p71f-memory-fix-01/RESULTS.md).
- **0014 has a wrong hunk header.** It declares `@@ -722,8 +722,13 @@` and
  its message says 6 insertions, but the body carries 5 (the comment, the
  `xclipse_gtt_only` flag and the new `.flags`). `git apply` rejects it as
  corrupt; `--recount` applies the visible content. The missing line is not
  recoverable from the repository; regenerate 0014 from the build tree to
  close this.
- **0007's bit-position change was wrong — fixed by 0016.** The 940's own
  `gc_10_4_0_sh_mask_m2.h` and the stock capture keep `COLOR_WR_POLICY` at
  bits 7:6 (GFX10.3 layout); 0007 moved it to 3:2 and emitted `0x00880004`
  instead of the stock `0x00800040`. Up to 0015 the fix was behind
  `RADV_XCLIPSE_RMILAYOUT=10`, off; 0016 makes it the default (measured
  `0x00800040` in the captured stream). 0007's value change (`CACHE_NOA` = 2)
  is correct.
  See [`../../docs/register-layout-audit-20260927.md`](../../../quasar/docs/register-layout-audit-20260927.md).
- `RADV_XCLIPSE_RSRC4GS=11` (`SPI_SHADER_PGM_RSRC4_GS` in the 940 layout) is
  off by default; no regression and no measured effect on the SM-S721B.
- SHA-256 of the collaborator's `icd_p71a.so`/`icd_p71b.so` is not recorded
  in the repository; the repository builds below are.

## ICD lineage

| ICD | Series | SHA-256 | Results |
| --- | --- | --- | --- |
| `icd_ref` | 0001..0007, P6.3 header | `B723A356…BA1187` | [p69c](../../../data/devices/SM-S721B/2026-09-27-p69c-01/RESULTS.md) |
| `icd_p69c` | + 0008, 0009 | `EDDB637E…1A5731` | same |
| `icd_p69d` | + 0010 | `b4674200…564f014` | [p69d](../../../data/devices/SM-S721B/2026-09-27-p69d-01/RESULTS.md) |
| `icd_p69f` | + 0011, 0012 | `b68731c1…a1fd51af` | [p69f](../../../data/devices/SM-S721B/2026-09-27-p69f-01/RESULTS.md) |
| `icd_p70n` | + 0013 | `f48ff580…dd6de9e8` | [Level 1](../../../data/devices/SM-S721B/2026-09-28-p70-level1/RESULTS.md) |
| `icd_p71a` | + 0014 | not recorded | [Level 2](../../../data/devices/SM-S721B/2026-09-29-level2-gamenative/RESULTS.md) |
| `icd_p71b` | + 0015 | not recorded | same |
| `icd_p71b` (repository build) | 0001..0015 from this repo | `ff1379b0…7d05f157` | [S926B confirmation](../../../data/devices/SM-S926B/2026-10-01-p71b-confirm-01/RESULTS.md) |
| `icd_p71b_0016` | + 0016 | `aa5c4c96…6abbe16a` | same |
| `P71f-0017` | + 0017 | `8bb870c8…e21fffc7` (stripped `2bd05c94…cd687be`) | [memory fix](../../../data/devices/SM-S926B/2026-10-01-p71f-memory-fix-01/RESULTS.md) |

## About 0001

The patch SHA-256 is
`4AA4D57590C0E1AF07DAEEE2FBB712017FBE69900D5E9C3F7912506E428A0D4A` and it
touches 88 paths. `git apply --check` and `git diff --check` were run in a
fresh detached worktree.

The combined patch is intentional: JimVulkan's repository is a flattened
Mesa 26.2.1 import rather than a patch series, and applying its semantic delta
to 26.3-devel crosses compiler, winsys, NIR, Android runtime and RADV internal
interfaces. Keeping the exact base and one generated patch makes the result
reproducible without pretending the old commits replay cleanly.

Device validation of 0001 alone is recorded under
`data/devices/SM-S926B/2026-09-20-radv263-clean-icd-01/` (classified matrix
`pass=9 unsupported=3 fail=0`, bidirectional cache separation, ACO control,
packed 8x8x1). The normal ACO path remains the default.
`RADV_QUASAR_INSTALL=1` is opt-in and fail-closed.
