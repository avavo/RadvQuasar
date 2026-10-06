# 0036 — revisão do compilador de shader (NIR + ACO) para o 940

Aplicar depois de 0001–0032 + 0033 + 0034 + [0035](../gpu-path-20261006/README.md). Pacote:
[perf5](../../../../packages/quasar940-adrenotools/perf5/README.md). **BUILT / NOT DEVICE-TESTED.**

## Como o compilador vê o 940

O 940 é híbrido: o processador de comandos e os registradores são GFX10.3, o núcleo de shader é GFX11.
A série resolve isso assim (`radv_shader.c`, `radv_device.c`):

- o ACO recebe `gfx_level = GFX11` (`hw.gfx11_isa`) e emite ISA GFX11;
- **as passadas de NIR antes do ACO** usam `ac_nir_set_options(compiler_info->ac)`, com
  `gfx_level = GFX10_3`;
- o diff da série no ACO é pequeno e não muda seleção de instruções nem otimização:
  - export FP16 desempacotado (bit 23, ABI do 940);
  - VOPD desligado;
  - `s_delay_alu` desligado;
  - guard de NSA para GFX10.

## Achados

| # | Achado | Tipo | Ação no 0036 |
| --- | --- | --- | --- |
| 1 | **Opcode inexistente no 940.** Com `GFX10_3`, o NIR liga `has_dot_2x16` e mantém `sdot/udot_2x16` (produto escalar inteiro de 16 bits). O ACO seleciona `v_dot2_i32_i16`/`v_dot2_u32_u16`, que têm `gfx11=-1` em `aco_opcodes.py`: o GFX11 removeu essas instruções. Em build de release, o assert não existe e o assembler emite um opcode que o hardware não tem. Só dispara com SPIR-V explícito (`SPV_KHR_integer_dot_product`, OpSDot/OpUDot com i16vec2): o NIR não cria isso sozinho | correção (risco de hang/lixo) | NIR segue a ISA: `has_dot_2x16 = false` (é reduzido a mul24 + add) |
| 2 | **O driver anunciava `integerDotProduct16Bit*Accelerated = true`**, levando o app a usar justamente o caminho do item 1. Também anunciava produto 8 bits de sinal misto como não acelerado, mas o GFX11 tem `v_dot4_i32_iu8` | correção/desempenho | Propriedades por ISA: 16 bits não acelerado; 8 bits misto acelerado |
| 3 | `sudot_4x8` (sinal misto 8 bits) desligado no NIR com `GFX10_3`: virava 4 multiplicações e somas em vez de uma instrução | desempenho ("mastigar" ao contrário: era uma instrução só) | `has_sudot_4x8(_sat) = has_accelerated_dot_product` |
| 4 | **`s_delay_alu` desligado** (0021) por importação do port do 920, **sem falha atribuída no 940**: o README do 0021 diz que é correção de contrato, e ambas as variantes passaram. É dica de agendamento do GFX11; sem ela o hardware resolve a dependência sozinho, possivelmente com mais bolhas | desempenho (A/B) | Knob `RADV_XCLIPSE_DELAY_ALU=1`, padrão inalterado (desligado). Entra na chave do cache de shader pelo hash dos knobs `RADV_XCLIPSE_*` |
| 5 | VOPD (dual-issue) desligado | mantido | Há evidência: emitir `v_dual_mov_b32` deu timeout de GPU (0020) |
| 6 | Wave64 em PS e CS (padrão RADV), wave32 na geometria (0025) | mantido | Wave32 em compute falhou em 4 casos de imagem/texel (P7.2) |
| 7 | Prólogo do PAL (`s_set_inst_prefetch_distance 0x3` no início de cada shader), knob `RADV_XCLIPSE_SHADER_PROLOGUE=1`, desligado | A/B | Sem mudança. O ACO já ajusta o prefetch de instruções em volta de laços |
| 8 | Agendador ILP geral do ACO | ok | Só o agendamento de pares VOPD foi pulado (`schedule_vopd`); o `schedule_ilp` continua rodando |
| 9 | Demais opções de ALU do NIR entre GFX10.3 e GFX11 (`mad32`, `fmulz`, `ffmaz`, `pack`, `shfr32`, 16 bits empacotado, saturação) | ok | Iguais nos dois níveis: os produtos escalares eram a única divergência |
| 10 | **Knobs de runtime invalidavam o cache de shader.** Todo `RADV_*`/`debug.radv_xclipse_*` não diagnóstico entra no UUID do cache, inclusive `HANG_WA`, `PWS`, `PREFETCH` e os knobs novos de ADPF/CBFLUSH, que só agem na gravação e no submit de command buffers. Trocar um deles num A/B recompilava todos os pipelines do RDR2 no carregamento seguinte | desempenho (carregamento) | Esses knobs saem da chave (lista de `radv_xclipse_knob_is_diagnostic`); `DELAY_ALU` continua na chave porque muda o código |
| 11 | Passadas novas de NIR: GS passthrough e viewport mask/swizzle (emulação de extensões NV) | ok | Só agem quando o jogo usa as extensões |

## Sobre "instruções mastigadas"

O ACO do 940 já não emite as formas co-emitidas (VOPD). A seleção de instruções é a do GFX11 upstream. As
duas divergências eram nos produtos escalares: uma gerava instrução que não existe e a outra deixava de
usar uma que existe. O próximo passo para tornar instruções mais simples ou mais complexas é medir, não
supor. O [`vk-alu-bench`](../../../tools/vk-alu-bench.c) mede custo por classe no Quasar e no driver Samsung
com o mesmo SPIR-V, e com `RADV_XCLIPSE_DELAY_ALU=1` mede também o efeito do `s_delay_alu` nas cadeias
dependentes (`fma_lat`, `rcp_lat`).

## Mudanças de comportamento padrão no 0036

- Shaders com produto escalar inteiro de 16 bits passam a usar mul24 + add, em vez de um opcode inexistente.
- Shaders com produto escalar de 8 bits de sinal misto passam a usar `v_dot4_i32_iu8`.
- Propriedades `VkPhysicalDeviceShaderIntegerDotProductProperties` iguais às de uma GPU GFX11.

Os demais itens ficam em knob, desligados.
