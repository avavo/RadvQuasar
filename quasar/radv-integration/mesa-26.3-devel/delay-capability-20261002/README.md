# 0021 — honor ACO `no_delay_alu` (2026-10-02)

Base: Mesa `26.3.0-devel`, `e1f3f372c4a661cd0e71a0cdafc4d469d56ecf35`,
Quasar production 0001–0020. Apply this patch after 0020, without addons.

RADV already sets `aco_info->no_delay_alu` for the Xclipse GFX11 shader core;
ACO copies it into `program->dev`. Its interface nevertheless inserted and
combined `s_delay_alu` based on `gfx_level` alone. Guard both passes with the
existing flag. No ISA encoding assumptions, new compiler knobs, delay logic,
memory policy or register mapping changes.

Reference: JimVulkan/radv-xclipse `a541db3351a497635f417734bd8af70cf1ce0f54`
has these guards; history includes them in the initial port `2c1bcb4`.
Credit: JimVulkan, MIT Xclipse modifications, upstream Mesa file licensing.
This is a source-contract correction, **not proof that executing the delay
instruction caused the game artifact or GPU timeout**.

Same `robust_texel` shader dump on S926B: 0020 has three textual
`s_delay_alu` occurrences, 0021 zero (IR/disassembly may duplicate an
instruction). Both executions PASS. Native regression: 14 compute, ABI
9/3/0, P6 35/2/0, 220 graphics equal to 0019, AHB/import/image-memory PASS.
GTO stayed 213, GPF=0. Six new layout matrices / 534 readbacks also PASS,
including installed Wrapper + explicit BCn layer; no visual reproduction.

Cuphead **0020 TESTED / FAIL**: corruption followed by GFX fence stall and
DEVICE_LOST. **0021 Cuphead visual/gameplay TESTED / FAIL** after delivery:
installed hash correct, GFX fences stall before loss, GTO213→214/GPF0.
Header→loss67.902 s vs108.859 s in 0020; not a controlled gameplay clock.
No visual fix by user report; GTA0021 NOT TESTED. TF remains
FAIL and was not rerun. No diag3/4, WAIT_AVAILABLE or UF0 in this package.

Replay: `quasar/scripts/verify-mesa-series.py <mesa> <fresh.json>`:
21 patches, 104 paths match the production source. Same NDK r29/API34,
Mesa build options and external source/build paths as the previous package.
`verify-diag-addon.py` keeps its historical default count, now accepts 21
explicitly; that option alone does not create a new diagnostic build.

Package metadata: `packages/quasar940-adrenotools/0021/meta.json`.
ZIP `AMD_RADV_Quasar_v0.2.1.zip` delivered to PC/phone Download, hashes match.
Only root `meta.json` + `vulkan.quasar.so`, no user configuration/cache edits.
[Logs, hashes, limitations and reproduction](../../../../data/devices/SM-S926B/2026-10-02-visual-delay-10/RESULTS.md).
