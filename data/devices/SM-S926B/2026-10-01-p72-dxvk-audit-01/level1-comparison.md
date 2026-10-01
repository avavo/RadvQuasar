Resultados: 210/220 idénticos byte a byte.

| Escena | Stock | Quasar | Resultado |
| --- | --- | --- | --- |
| blend_factors_bgra8 | DONE | DONE | EXACTO (1/1) |
| blend_factors_r11g11b10f | DONE | DONE | EXACTO (1/1) |
| blend_factors_r5g6b5 | DONE | DONE | EXACTO (1/1) |
| blend_factors_rgb10a2 | DONE | DONE | EXACTO (1/1) |
| blend_factors_rgba16f | DONE | DONE | EXACTO (1/1) |
| blend_factors_rgba8 | DONE | DONE | EXACTO (1/1) |
| blend_factors_srgb | DONE | DONE | EXACTO (1/1) |
| blend_logic | DONE | DONE | EXACTO (1/1) |
| blend_ops_rgba16f | DONE | DONE | EXACTO (1/1) |
| blend_ops_rgba8 | DONE | DONE | EXACTO (1/1) |
| blit | DONE | DONE | **3 de 5 distintos** |
| clear_att | DONE | DONE | EXACTO (3/3) |
| clear_ds | DONE | DONE | EXACTO (10/10) |
| clear_img | DONE | DONE | **1 de 48 distintos** |
| clear_rp | DONE | DONE | **1 de 60 distintos** |
| copy_buf | DONE | DONE | EXACTO (2/2) |
| copy_img | DONE | DONE | EXACTO (7/7) |
| depth_bias_d16 | DONE | DONE | EXACTO (2/2) |
| depth_bias_d32f | DONE | DONE | EXACTO (2/2) |
| depth_d16 | DONE | DONE | EXACTO (2/2) |
| depth_d24s8 | SKIP | SKIP | sin resultados |
| depth_d32f | DONE | DONE | EXACTO (2/2) |
| depth_d32fs8 | DONE | DONE | EXACTO (3/3) |
| depth_ops | DONE | DONE | EXACTO (2/2) |
| depth_sample_d16 | DONE | DONE | EXACTO (3/3) |
| depth_sample_d32f | DONE | DONE | EXACTO (3/3) |
| depth_x8d24 | SKIP | SKIP | sin resultados |
| draw_indexed16 | DONE | DONE | EXACTO (1/1) |
| draw_indexed32 | DONE | DONE | EXACTO (1/1) |
| draw_indirect | DONE | DONE | EXACTO (1/1) |
| draw_instanced | DONE | DONE | EXACTO (1/1) |
| draw_restart | DONE | DONE | EXACTO (1/1) |
| draw_topology | DONE | DONE | EXACTO (1/1) |
| mipgen | DONE | DONE | EXACTO (8/8) |
| mrt4 | DONE | DONE | EXACTO (4/4) |
| mrt8 | DONE | DONE | EXACTO (8/8) |
| msaa_2x | DONE | DONE | EXACTO (2/2) |
| msaa_4x | DONE | DONE | EXACTO (2/2) |
| msaa_8x | SKIP | SKIP | sin resultados |
| msaa_cmdresolve_4x | DONE | DONE | EXACTO (2/2) |
| msaa_depth_4x | DONE | DONE | EXACTO (2/2) |
| msaa_f16_4x | DONE | DONE | EXACTO (2/2) |
| msaa_mask_4x | DONE | DONE | EXACTO (2/2) |
| msaa_rgbx_2x | DONE | DONE | **1 de 2 distintos** |
| msaa_rgbx_4x | DONE | DONE | **1 de 2 distintos** |
| msaa_rgbx_8x | SKIP | SKIP | sin resultados |
| msaa_shading_4x | DONE | DONE | **1 de 2 distintos** |
| stencil_d24s8 | SKIP | SKIP | sin resultados |
| stencil_d32fs8 | DONE | DONE | EXACTO (3/3) |
| stencil_s8 | DONE | DONE | EXACTO (2/2) |
| tex_bc | DONE | DONE | EXACTO (1/1) |
| tex_dims | DONE | DONE | EXACTO (1/1) |
| tex_formats | DONE | DONE | EXACTO (1/1) |
| tex_int | DONE | DONE | EXACTO (1/1) |
| tex_mip | DONE | DONE | **1 de 1 distintos** |
| tex_sampling | DONE | DONE | EXACTO (1/1) |
| vtx_formats | DONE | DONE | **1 de 1 distintos** |

| Escena | Resultado | Formato | Estado | Detalle |
| --- | --- | --- | --- | --- |
| blit | down_nearest | RGBA8 | DIFF | 59/851 texels, max byte diff 210, box x0..36 y0..22 |
| blit | to_srgb_half | SRGBA8 | DIFF | 63/1024 texels, max byte diff 1, box x0..31 y0..31 |
| blit | up_linear | RGBA8 | DIFF | 1596/16384 texels, max byte diff 1, box x0..127 y0..127 |
| clear_img | R8UI_m1_l1 | R8UI | DIFF | 1024/1024 texels, max byte diff 135, box x0..31 y0..31 |
| clear_rp | R8UI_cv4 | R8UI | DIFF | 4096/4096 texels, max byte diff 135, box x0..63 y0..63 |
| msaa_rgbx_2x | resolved | R5G6B5 | DIFF | 140/16384 texels, max byte diff 32, box x61..116 y4..61 |
| msaa_rgbx_4x | resolved | R5G6B5 | DIFF | 68/16384 texels, max byte diff 32, box x62..116 y4..58 |
| msaa_shading_4x | resolved | RGBA8 | DIFF | 41/16384 texels, max byte diff 1, box x4..119 y6..120 |
| tex_mip | color | RGBA8 | DIFF | 4043/32768 texels, max byte diff 62, box x192..255 y0..63 |
| vtx_formats | color | RGBA8 | DIFF | 253/10240 texels, max byte diff 67, box x0..15 y32..47 |

Capacidades distintas:
- vtx_formats: stock ['CAP vfmt=90 vertex=0'] / quasar ['CAP vfmt=90 vertex=1']
