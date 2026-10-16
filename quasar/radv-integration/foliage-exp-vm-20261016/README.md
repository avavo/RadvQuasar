# Foliage fix: VM bit on the last pixel-shader export (Xclipse 940)

## Symptom

Alpha-tested foliage (leaf cards, grass, fences) renders as opaque squares or polygons. It was
seen in Far Cry 2 (DXVK 2.3.1 D3D9, Winlator Ludashi 2.8.2) and Ghost of Tsushima (vkd3d-proton
D3D12). The cause is in the driver and is present in every Quasar build since p69c.

## Cause (PROVEN)

On the 940, pixels killed by `discard`/`demote` keep their colour out, but **still write depth**:

- A killed hole of the leaf card keeps depth 0.5.
- Whatever is drawn behind it later (the sky, other foliage, the colour pass after a Z-prepass)
  is rejected there.

ACO compiles the 940 shaders with the GFX11 ISA, whose EXP encoding has no VM ("valid mask") bit,
so ACO never sets bit 12. The 940 shader core still forwards the pixel valid mask to its depth
block only when the last PS export carries bit 12, as the vendor compiler emits it.

IB capture of the same discard shader (`libquasar_ib_capture.so`, `vk-foliage-probe killonly`):

| Driver | Last export | Null export (all killed) | Hole depth |
| --- | --- | --- | --- |
| Samsung | `f880180f` (done + VM) | `f8001800` (done + VM) | 0.750 |
| Quasar | `f880080f` (done only) | n/a | 0.500 |

The register state is not the cause:

- DB_SHADER_CONTROL is 0x850 on both drivers: KILL_ENABLE, EARLY_Z_THEN_LATE_Z, ALPHA_TO_MASK_DISABLE.
- Forcing LATE_Z, `RADV_DEBUG=nohiz` or `RADV_XCLIPSE_DEPTH_SYNC=1` changes nothing.

## Fix

- `aco_compiler_options::xclipse_exp_valid_mask`: the assembler sets bit 12 on the export that
  `fix_exports()` marks `valid_mask` (the last PS export: MRT, MRTZ or null). This applies only
  when RADV targets the 940 with the GFX11 ISA.
- Knob: `RADV_XCLIPSE_EXP_VM=0` / `debug.radv_xclipse_exp_vm=0` restores the plain GFX11
  encoding. The default is 1.
- Cache identity: the policy string `quasar940-exp-vm-default-v1` is folded into the cache UUID.
  The profile pins `radv_build_id_override`, so without it, caches written by an older build are
  reused. That was measured: the first test build still showed squares in Far Cry 2 until the
  UUID changed.

Files: `aco_assembler.cpp`, `aco_ir.cpp`, `aco_ir.h`, `aco_shader_info.h`, `radv_shader.c`,
`radv_physical_device.c`. The vendored-mesa source profile has the six hashes updated.

`parity-0022-xclipse940-ps-export-valid-mask.patch` is the same fix for the Quasar 4 Paridade
(v0.2.7) profile. That build was used for the first device tests.

## Validation

See [RESULTS](../../../data/devices/SM-S721B/2026-10-16-foliage-exp-vm/RESULTS.md).
Probe: `quasar/tools/vk-foliage-probe.c` with the `leaf-*.frag` shaders.
