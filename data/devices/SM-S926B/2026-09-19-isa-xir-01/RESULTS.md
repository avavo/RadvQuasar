# Offline session 2026-09-19 — ISA/XIR compositional slice (no ADB)

Host-only work. No device attached, no submits, no GPU claims. All GPU
statements below refer to previously recorded evidence, not to this session.

## Fetched (references/, offline cache)

- `references/radv-xclipse-patches`: full clone of
  mxxme-dev/radv-xclipse-patches (16 commits) — Mesa upstream base, 920,
  Termux non-root; Vulkan init OK, shaders compile, submit reaches GPU
  (ip=0), basic rendering alive, WSI broken (modifiers/DRI3 sandbox).
- `references/gpuinfo-51865.html`: Vulkan GPUInfo report 51865, unchanged —
  still `Wrapper(Samsung Xclipse 960 (RADV PHOENIX))` on Windows x86_64,
  i.e. AMD APU (RDNA3.5 GFX1201 class) behind a wrapper driver; only the
  `0x144D/0x73A0/family-147` identity circulates publicly and corroborates
  the Quasar profile. Limits/extensions are AMD hardware, irrelevant to
  Xclipse. Xclipse-960/RADV/GFX1201/Windows list stays empty (0 reports).
- `references/mesa-{isaspec,nir-index,android,radv}.html`: docs.mesa3d.org
  snapshot — ISASPEC XML→encoder framework, NIR/ALU docs, Android
  cross-file notes (API 34, android-stub, mesa_clc, vendor remount +
  patchelf soname, debug./vendor. properties via os_get_option), RADV
  scope (amdgpu KMD; sgpu out-of-tree) + command/PM4, shader compile and
  hang/fault debug sections.
- `people.freedesktop.org/~jani/mesa-hawkmoth/download.html`: still
  unreachable from here (go-away 418); content is generic Mesa docs +
  Hawkmoth (Sphinx C autodoc via Clang), no port content. Not a blocker.
- `radv-xclipse/` (JimVulkan, Mesa 26.2.1): already in tree, clean at
  b14b877, remote unchanged on fetch. 920 fully works (graphics+compute);
  940/950/960 explicitly not compatible for now.
- Toolchain found on machine, no download needed: C via
  `tools/zigx/zig-x86_64-windows-0.15.2/zig.exe` (`zig cc`, clang 20.1.2);
  Python 3.12.8 embeddable extracted to Temp for evidence scripts.
  NDK/MSVC absent — host C builds below use `zig cc`; Android/NDK builds
  untouched.

## 920 ↔ 940 static mapping (no ADB)

- Premise holds: same sgpu KMD family and submit model
  (BO→VA→BO_LIST→IB→CS→WAIT_CS→readback), same single-heap UMA model
  (confirmed independently by `RADV_XCLIPSE_PAL_HEAPS`), same MTYPE
  divergence (default 0/PAL on `0x73a0`, upstream 3; `radv_amdgpu_bo.c`),
  same graphics user-fence quirk (off on `0x73a0` unless
  `RADV_XCLIPSE_UF`; `radv_amdgpu_cs.c:1806-1842`).
- All Xclipse branches in radv-xclipse key on `pci_id == 0x73a0` with no
  920/940 split in winsys — the 940 gap is above winsys (ACO/GFX IP,
  firmware/queues, graphics pipeline state), not in BO/VA/CS plumbing.
- Identity tri-anchored: vendor `0x144D`, device `0x73a0`, family 147,
  KMD wavefront 32 (`quasar/src/xclipse_profile.c`); wrapper `deviceUUID`
  carries `0x04600200` vs Quasar `chip_rev 0x02600200` (Samsung 940 JSON) —
  chip-id per model, same family/device. Treat as UNCONFIRMED for 960.
- Kernel open (`vendor/SM-S926B-opensource`, s5e9945/erd9945) confirms the
  940 platform side; 920 (s5e8535) is not in this tree — expected, model
  differs, KMD interface is what's shared.
- `vulkan.samsung.so` (44 MB) + `libdrm_sgpu.so` present in `vendor/`;
  no new decompilation in this session — static analysis stays at
  `source-analysis/` + prior LOCAL_FINDINGS.

## Code changes (this session)

1. `quasar/src/sgpu_xirp.c` — compositional encoder is now fail-closed:
   PUSH immediate domain validated *before* touching the destination
   (fixes golden-equivalence test aborting after `bad63 ready` with
   exit 1); removed leftover `dispatch ssbo off=` debug print from the
   encode path. SSBO path already validated before `memset`.
2. `quasar/src/sgpu_isa.c` (new) — implements `sgpu_isa.h`: resource-bound
   load-offset predicate (64/128/256 KiB + explicit large anchors, alias
   of byte 64 rejected), PUSH-domain constant predicate, A/B form
   classifier (`<0x1000` vs literal-carried), field encoders (SSBO load
   word, SSBO select `0x4a000081/82`, PUSH compact/literal returning
   length 1/2, SSBO store pair), `LOAD_IMM` hard `-ENOTSUP` (blocker #2,
   no evidence), and `emit_program` delegating bytes to the golden
   emitters so predicates and bytes cannot diverge.
3. `isa/xclipse-isa.xml` (new) — spec for proven forms only
   (PREFIX/LOAD_SSBO_A/B, ADD_PUSH_IMM, ADD_SSBO_SELECT, STORE_SSBO,
   NOP_PAD, END-inferred) with encoding, known semantics, confidence and
   evidence pointers; blockers #1 (store offset) and #2 (const→reg) open.
4. `quasar/tests/test_isa.c` (new) + `quasar/scripts/build-isa-xir-host.ps1`
   (new, `zig cc`, cmd-routed stderr like `capture-adb.ps1`): host-only
   ISA + XIRP golden-equivalence harness.

## Host results (zig cc, no ADB)

- `quasar/build-isa-xir-host-20260919-03`:
  `xir_prog_unit=PASS positives=26 negatives=16 golden_equivalence=1 gpu_tested=0`
  `isa_unit=PASS positives=32 negatives=13 golden_equivalence=1 gpu_tested=0`
- Pre-existing `quasar/build-xirprog-host-20260919-01` binaries aborted at
  `bad63 ready` (exit 1) — root-caused and fixed above, not a GPU issue.

## Regression note (pre-existing, environmental, not this change)

- Full python evidence suite on Windows: 174 tests, 59 failures + 26
  errors — all of the hash-mismatch class. Verified example:
  `2026-09-14-quasar-xir-ssbo0/create.log` HEAD blob sha256 ==
  recorded `logSha256` (`DBD0…`), working-tree bytes differ (CRLF/LF
  normalization under `core.autocrlf=true` vs `eol=lf`). `git status`
  shows clean because filters mask it, but the tests hash raw bytes.
  Several other failures are stale layout expectations. None touch the
  files changed here. Fix is a `core.autocrlf=false` checkout or
  hash-normalized tests — deliberately NOT done here (would rewrite
  history or 59 expectations).
- GPU revalidation on S926B still required before any ISA domain widening
  or RADV fork work: STORE-offset sweep, CONST→reg sweep, then
  dispatch/dims + descriptor generalization. ADB was absent this session
  by request.
