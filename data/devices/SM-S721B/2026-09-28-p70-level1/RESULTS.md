# P7.0 — Nível 1: bateria gráfica contra o driver Samsung, 9 bugs corrigidos (SM-S721B, 2026-09-28)

**Classificação: PROVEN no SM-S721B, sem nenhuma variável de ambiente.** ICD final
`icd_p70n.so` SHA-256 `f48ff5804945c2080ec0c0b49a482e7ccd8ba8871d2def387a711756dd6de9e8` =
série 0001..0012 + **0013** (`quasar/radv-integration/mesa-26.3-devel/p70-level1-20260927/`).
Harness `quasar/tools/vk-scenes.c` (`vkscenes` SHA-256 `be0554cf…`), shaders em
`quasar/tests/graphics/scenes/`, comparação `quasar/scripts/compare-scenes.py`.

## Resultado

| | p69f (antes) | p70n (depois) |
| --- | --- | --- |
| Resultados idênticos byte a byte ao stock | 69 / 220 | **210 / 220** |
| Escenas inteiras perdidas (command buffer sem efeito) | 37 resultados | 0 |
| Repetição (p70n × p70n, stock × stock) | — | 220/220 e 220/220 |
| Matriz ABI / P6 (scripts originais) | 9/3/0, 35/2/0 | **9/3/0, 35/2/0** |
| Triângulo alternado com o stock (`seq-p69c.sh`) | 10/10 | **pequeno 5/5, grande 5/5** |

57 cenas, uma por processo, cada uma renderiza offscreen e grava cada resultado; o
stock (`libvulkan.so` do sistema) e o Quasar (ICD por `dlopen`) rodam o mesmo binário.
Os shaders só usam frações binárias exatas, para que diferença de compilador não mude um
LSB. Cobertura: texturas (filtros, wrap, mips, aniso, 22 formatos, BC, inteiros, cubo,
array, 3D), depth/stencil (D16, D32F, D32FS8, S8, ops, bias, clamp, amostragem e
comparação), blending (19×19 fatores em 7 formatos incluindo RGBX, ops, alfa separado,
constantes, write masks, logic ops), MSAA (2×/4×, depth, sample shading, sample mask,
alpha-to-coverage, resolve por render pass e `vkCmdResolveImage`, FP16, R5G6B5),
indexado 16/32 com `vertexOffset`, primitive restart, instancing com `firstInstance`,
indirect/multi-draw, topologias, 36 formatos de vértice, MRT 4 e 8, clears (render pass,
`vkCmdClearAttachments`, imagem, depth/stencil), cópias, blits e mipgen.

## Bugs encontrados e corrigidos (patch 0013)

| # | Sintoma | Causa | Correção |
| --- | --- | --- | --- |
| 1 | Qualquer passo com depth attachment perdia **toda** a cor | o mapa do kernel (MGFX) move `DB_DEPTH_INFO` 0x00f→0x007 e espalha os `*_BASE_HI`; RADV escrevia em *runs*, que só remapeiam o 1º registro: `DB_Z_INFO` e as bases caíam em `DB_DEPTH_BOUNDS`, `DB_*_CLEAR` e `PA_SC_SCREEN_SCISSOR_TL/BR` | escrita registro a registro quando o mapa está ativo (`RADV_XCLIPSE_RUNCHECK` achou os 2 runs) |
| 2 | Alfa sempre 0xFF (uploads, clears, texturas) | bit 20 do EXP (hack P6.5, default `0x300000`) força A=1.0 com o export novo | `RADV_XCLIPSE_COLOREXP_BITS` passa a 0 |
| 3 | Draws com mais de ~36 vértices perdiam o command buffer | NGG culling (várias waves) quebrado no 940; o stock usa NGG passthrough | NGG culling desligado no 940 (`RADV_PERFTEST=nggc` religa) |
| 4 | Blending: lixo diferente a cada execução | export 32_ABGR com blend; o stock escreve FP16_ABGR e exporta 4×f32 com **bit 23** | modo `RADV_XCLIPSE_COLOR32=3` (padrão): FP16_ABGR no registro e no estado RB+/SX, ACO exporta 4×f32 com bit 23 (NIR e epilog) |
| 5 | MRT: G=R ou A=B em alguns alvos | nesse modo o 940 lê os canais em pares e, se os dois VGPRs do par estão no mesmo banco (reg%4), o segundo recebe o valor do primeiro | os 4 canais em VGPRs consecutivos (operandos vector-aligned), como o compilador do stock |
| 6 | MSAA: grade de amostras soltas | o CB do 940 é estilo GFX11, sem FMASK | `has_fmask=false` no 940; DCC em MSAA só com FMASK (`use_fmask`, não só o flag de debug) |
| 7 | MSAA 2× errado | `CB_COLOR_ATTRIB` Samsung: `NUM_SAMPLES[2:0] | NUM_FRAGMENTS[4:3]` (stock: 2×=0x09, 4×=0x12) | codificação Samsung no 940 |
| 8 | Alpha-to-coverage sem efeito | `ALPHA_TO_MASK_DISABLE=1` forçado no 940 | só quando A2C está desligado (como o stock: 0x810/0x010) |
| 9 | Depth bias constante em D16 pela metade | stock usa `POLY_OFFSET_NEG_NUM_DB_BITS=-15` (0xf1) | -15 no 940 |

Capacidades alinhadas ao stock (o hardware não faz, medido):

- **Filtro linear** removido para 16-bit UNORM/SNORM, 32-bit float e depth: bilinear de
  R16/RGBA16/R32F/RGBA32F saía até 135/255 longe da referência de CPU (RGBA8: 1). O stock não
  anuncia `FILTER_LINEAR` exatamente nesses formatos.
- **MSAA 8×** removido (renderizava lixo; o stock limita a 4×).
- Também revertido do 920 para o 940: as dicas RB+ (`SX_MRTx_BLEND_OPT`) voltam ao normal,
  como o stock programa.

Leitura do stock: os pacotes `0x6A`/`0x9B` do driver Samsung são **pares
(offset, valor)** (estilo `SET_*_REG_PAIRS`), não runs; `pm4-state-diff.py` e
`pm4-dump.py` agora decodificam assim (a leitura antiga sugeria registros deslocados que
não existem). `quasar/scripts/mgfx-names.py` gera nomes físicos a partir do mapa do kernel.

## Diferenças que restam (10/220, não são bugs do driver)

| Resultado | Motivo |
| --- | --- |
| `vtx_formats` (1 célula) | o stock não suporta R16G16B16_SFLOAT como vértice (célula preta no stock) |
| `clear_img`/`clear_rp` R8UI | valor uint fora do intervalo (0x12345678 em R8): comportamento definido pela implementação |
| `blit` ×3 | ±1 no linear e escolha de amostra no nearest reduzido: arredondamento dos shaders de meta |
| resolve R5G6B5 2×/4×, sample shading 4× | amostras idênticas; ±1 LSB no arredondamento do resolve |
| `tex_mip` aniso 16× | parâmetros do filtro anisotrópico (threshold/bias) diferentes; visualmente igual |

Brutos: `raw/report-p69f.md` (primeira passada), `raw/report-p70n.md`, logs de cada
cena, tabelas de capacidades (`caps-*.txt`), PNGs das diferenças restantes, matrizes
compute e sequências do triângulo.
