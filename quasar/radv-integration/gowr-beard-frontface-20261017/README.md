# Two-sided materials black: FRONT_FACE_ALL_BITS (Xclipse 940)

## Symptom

God of War Ragnarök (vkd3d-proton 3.0.0) draws Kratos' beard and the back of his hair as solid
black shapes. Their silhouettes are correct, the edges are blocky, and TAA spreads the result.
The Samsung driver and JimVulkan/radv-xclipse render it correctly on the same chip.

## Cause (PROVEN on SM-S721B)

**What Quasar did:**

- `radv_emit_rast_samples_state()` wrote `SPI_BARYC_CNTL.FRONT_FACE_ALL_BITS = 1` on the 940.
  The value was copied from the Samsung driver's register dump.
- The Samsung compiler reads the front-face VGPR as an integer mask, but ACO reads it as a float
  (+1.0 front, -1.0 back):
  - `load_front_face` is `fgt(face, 0)`;
  - with `optimize_load_front_face_fsign`, `front ? a : -a` becomes `fsign(face) * a`.

**Result:** with ALL_BITS=1, every two-sided (cull NONE) draw that reads `SV_IsFrontFace` /
`gl_FrontFacing` sees "back" everywhere.

- Hair and beard cards flip their normal on the front face, and the lighting goes black.
- Single-sided draws are unaffected: with back or front culling, RADV replaces the face with a
  constant (`radv_nir_opt_fs_builtins.c`).

Upstream RADV, radeonsi and JimVulkan (which also runs the 940) write 0.

## Fix

- The default is `FRONT_FACE_ALL_BITS = 0`.
- `RADV_XCLIPSE_FFALLBITS=1` / `debug.radv_xclipse_ffallbits=1` restores the stock value for A/B.

## Also in this change

- **`radv_has_pops()` returns false on the 940** (`RADV_XCLIPSE_POPS=1` re-enables it):
  - `vk-pops-probe`: 64 overlapping increments inside the interlock end at 18-21, the same as
    without it, so the interlock gives no ordering or exclusion.
  - The Samsung driver does not expose `VK_EXT_fragment_shader_interlock`.
  - This was not the beard's cause: JimVulkan exposes it and is equally broken (27-32).
- **New probes:**
  - `vk-frontface-probe` + `frontface.frag`;
  - `vk-pops-probe` + `pops-il/noil.frag`;
  - `vk-partition-probe` + `partition-check.frag`: self-checking partitioned subgroup ops in a
    fragment shader, PASS;
  - `vk-features-dump`: Vulkan 1.1-1.4 feature diff between drivers.
- **`vk-scenes`:** with `QUASAR_UNIFIED_LAYOUTS=1`, every scene runs with
  `VK_KHR_unified_image_layouts` enabled, the way vkd3d-proton does. 220/220 readbacks are
  identical with and without it.

## How it was found

1. The friend's device showed the beard correct with JimVulkan's driver built unmodified.
2. The exposed extensions and features of both drivers were diffed.
3. The candidates vkd3d-proton uses were probed: unified layouts, partitioned ops, interlock.
4. An offline code comparison flagged `FRONT_FACE_ALL_BITS`. `vk-frontface-probe` confirmed it,
   and the game then confirmed the fix.

[RESULTS](../../../data/devices/SM-S721B/2026-10-17-gowr-beard-frontface/RESULTS.md)
