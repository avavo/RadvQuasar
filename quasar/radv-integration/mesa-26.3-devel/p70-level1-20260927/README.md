# P7.0 — Nível 1 (bateria gráfica contra o stock)

Resultados: [`data/devices/SM-S721B/2026-09-28-p70-level1/RESULTS.md`](../../../../data/devices/SM-S721B/2026-09-28-p70-level1/RESULTS.md).

## Patch

`0013-p70-level1-fixes.patch` aplica sobre a série até 0012 (árvore `icd_p69f`) e produz
`icd_p70n.so` (`F48FF580…DE9E8`). Uma linha por correção, arquivos tocados:

| Correção | Arquivos |
| --- | --- |
| Runs DB escritos registro a registro com o mapa MGFX | `radv_cmd_buffer.c` (`radv_gfx6_emit_fb_ds_state`) |
| `RADV_XCLIPSE_COLOREXP_BITS` padrão 0 | `aco_assembler.cpp` |
| NGG culling desligado no 940 | `radv_physical_device.c` |
| Export FP16_ABGR como 4×f32 + bit 23 (`RADV_XCLIPSE_COLOR32=3`, padrão) | `radv_pipeline_graphics.c`, `radv_pipeline.c`, `radv_shader.c`, `ac_nir.h`, `ac_nir_lower_ps_late.c`, `aco_shader_info.h`, `aco_ir.{h,cpp}`, `aco_select_ps_epilog.cpp`, `aco_select_nir_intrinsics.cpp`, `aco_isel_helpers.cpp`, `aco_lower_to_hw_instr.cpp`, `aco_instruction_selection.h`, `aco_assembler.cpp` |
| Canais do export em VGPRs consecutivos (bancos) | `aco_select_nir_intrinsics.cpp`, `aco_select_ps_epilog.cpp` |
| Sem FMASK no 940; sem DCC em MSAA sem FMASK | `ac_gpu_info.c`, `radv_image.c` |
| `CB_COLOR_ATTRIB` Samsung para MSAA | `ac_descriptors.c` |
| Alpha-to-coverage | `radv_cmd_buffer.c` (`DB_SHADER_CONTROL`) |
| Dicas RB+ normais no 940 | `radv_cmd_buffer.c` (`radv_emit_cb_render_state`) |
| Depth bias D16 (-15) | `radv_cmd_buffer.c` (`radv_emit_depth_bias_state`) |
| Sem filtro linear em 16-bit norm/32-bit float/depth; MSAA até 4× | `radv_formats.c`, `radv_physical_device.c` |

Variáveis novas/alteradas: `RADV_XCLIPSE_COLOR32` (0 upstream, 1 = 32_ABGR de 0012,
2 = experimento de P6.9e, **3 = padrão**), `RADV_XCLIPSE_COLOREXP_BITS` (padrão agora 0),
`RADV_PERFTEST=nggc` religa o NGG culling.

## Ferramentas

No telefone (em `/data/local/tmp/quasar-p69c/`, `vkscenes` e `spv/` em `l1/`):

- `run-scenes.sh <label> <icd|system> [cena...]` — todas as cenas, um processo cada.
- `probe-dbg.sh`, `sweep-quads.sh` — sondas de bisseção (`dbg<N>`, contagem de quads).
- `probe-env.sh`, `probe-cfg.sh` — mesma cena sob variáveis de ambiente.
- `capture-scene.sh` — IBs + BOs de uma cena com o interposer, stock e ICD.
- `runcheck.sh` — `RADV_XCLIPSE_RUNCHECK` em todas as cenas (os relatórios saem no logcat).

No PC:

- `build-icd.ps1 -Name <x>` — build incremental de `C:\Users\marik\qbuild\mesa`.
- `probe-cfg.ps1` + `cfgcmp.py` — roda configurações e compara cada resultado com o stock.
- `capsdiff.py` — diferença das tabelas de capacidades (cena `caps`).
- `quasar/scripts/compare-scenes.py` — relatório stock × Quasar com PNGs das diferenças.
- `quasar/scripts/pm4-dump.py`, `pm4-state-diff.py --draw N`, `mgfx-names.py`,
  `make-patch.py`.
