# God of War Ragnarök black beard: gl_FrontFacing always "back" (2026-10-17)

The probes ran on SM-S721B (Xclipse 940). The game test ran on the 12 GB Galaxy of a tester,
GameNative with vkd3d-proton 3.0.0. No logcat or private capture is published.

## Game

| Driver | Kratos' beard (main menu) |
| --- | --- |
| Quasar v0.4.4 + foliage fix | black |
| + interlock hidden | black |
| JimVulkan radv-xclipse e4b202e (built unmodified) | correct |
| **Quasar v0.4.4 + foliage fix + this change** | **correct** |

## vk-frontface-probe (two-sided draws, cull NONE)

The cells are the same full-screen triangle with frontFace CCW and then CW. Because of the Vulkan
Y flip, cell 0 is the back face. R = facing; G and B = the flipped normal is finite with the
expected sign.

| Driver | Cell 0 (back) | Cell 1 (front) |
| --- | --- | --- |
| Samsung | (0,255,255) | (255,255,255) |
| JimVulkan | (0,255,255) | (255,255,255) |
| Quasar v0.4.4 / Parity | (0,255,255) | **(0,255,255)**, front read as back |
| Quasar + fix | (0,255,255) | (255,255,255) |
| Quasar + fix, `RADV_XCLIPSE_FFALLBITS=1` | (0,255,255) | (0,255,255) |

## Other checks

- **Interlock:** `vk-pops-probe` expects 64. Quasar gives 18-21 with and without the interlock;
  JimVulkan gives 27-32. It is broken on the chip.
- **Partitioned subgroup ops in a fragment shader:** `vk-partition-probe`, 4 seeds, 65536/65536
  pixels green.
- **Unified image layouts:** vk-scenes with `QUASAR_UNIFIED_LAYOUTS=1` vs normal, 220/220
  identical.
- **Feature diff, Quasar vs JimVulkan:**
  - only in Quasar: protectedMemory, pipelineProtectedAccess, and the PARTITIONED subgroup bit;
  - Quasar exposes 49 extra extensions, of which vkd3d-proton uses six;
  - JimVulkan alone exposes `VK_EXT_fragment_shader_interlock`.
- **Regression:**
  - L1 scenes with the fix: 220/220 identical to v0.4.4 + foliage fix;
  - `vk-foliage-probe` still 0 failures.
- `mesa-source.py`: source_identity PASS (13012 files).

## Not covered

- No CTS run.
- Other two-sided materials (cloth, foliage, other characters' hair) are expected to improve but
  were not checked individually.
