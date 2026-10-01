# P6.9 (parte 2) — padrão de blocos por tile e dois bugs de cache-policy GFX10 vs GFX11 (2026-09-24)

> **Correções (P6.9c e auditoria de layout, 2026-09-27):**
>
> - **Causa:** os blocos alinhados a 16/32 px eram **bins pulados** pelo bloco
>   Samsung `CVC_*` (`ALLOW_SKIP_BIN`), que o Quasar nunca inicializava. A
>   linha `0x028374 PA_SC_CLIPRECT_0_EXT 0x81000000 NOT_WRITTEN` do
>   `draw-state-comparison.tsv` do P6.8, lida nesta sessão, era o `CVC_CNTL` —
>   ficou sem investigação aqui. Ver
>   [P6.9c](../../SM-S721B/2026-09-27-p69c-01/RESULTS.md).
> - **`fs=1024` no grande e `fs=312` no pequeno são cobertura completa**
>   (com cor constante o Quasar conta ~1/4 do stock; com saída por pixel conta
>   igual). A comparação com `1152` era inválida.
> - **A mudança de posição de bits em `CB_RMI_GL2_CACHE_CONTROL` está errada:**
>   o 940 mantém as posições GFX10.3 nesse registro (header do kernel + captura
>   stock `0x00800040`). A mudança de valor (`CACHE_NOA` = 2) está certa. Ver
>   a [auditoria](../../../../quasar/docs/register-layout-audit-20260927.md).
>   Desfeita por padrão pelo patch 0016, medido neste aparelho em
>   [2026-10-01](../2026-10-01-p71b-confirm-01/RESULTS.md).
> - O próximo passo `RADV_XCLIPSE_CBGL2` ficou sem objeto e não foi testado.

**Resultado: dois bugs reais de encoding corrigidos (mantidos), mas nenhum
dos dois — nem uma terceira hipótese de sincronização — explica a
variabilidade de `fs_invocations`. A causa raiz continua ANALYZED, NOT
PROVEN.** Achado principal desta parte: o "corte perto do ápice" descrito
em P6.7 era uma coincidência de geometria, não o padrão real.

## Identidade e método

- SM-S926B / Xclipse 940 / Android 16 / sem root; ADB `RQCWC05E23D`.
- ICD base `icd_fbflush.so`, SHA-256 igual à de P6.7/P6.8/P6.9-parte-1
  (`1798539d5e...`) até os fixes desta sessão.
- Harness `gfx/vktri-p68v2` (fonte `quasar/tools/vk-triangle-offscreen.c`,
  já continha `QUASAR_BIG_TRIANGLE` de sessões anteriores).

## Parte A: o padrão real não é "corte perto do ápice"

P6.7 observou que a execução "ruim" cobre o triângulo pequeno linha a
linha até certo ponto e depois nada, perto do ápice (y≈40-56), e
interpretou isso como um efeito ligado à geometria estreita do triângulo
ali. Rodando `QUASAR_BIG_TRIANGLE=1` (triângulo que cobre a viewport
inteira, sem ápice estreito dentro da janela visível — `vertices_big` em
`vk-triangle-offscreen.c`) o mesmo padrão de perda aparece, provando que
**não é um efeito de geometria**.

Comando:

```sh
QUASAR_BIG_TRIANGLE=1 QUASAR_QUERY_PROBE=1 QUASAR_LINEAR_IMAGE=1 \
  QUASAR_CAPTURE_DIR=<dir> ./gfx/vktri-p68v2 <icd> gfx/triangle.vert.spv gfx/triangle.frag.spv
```

`fs_invocations=1024` (`red_pixels=4096`, cobertura total) é o valor
correto para essa geometria — análogo ao `1152` do triângulo pequeno.
Capturas RGBA brutas em [`raw/`](raw/): `bigtri-fs1024-full.rgba` (bom),
`bigtri-fs704.rgba`, `bigtri-fs544.rgba`, `bigtri-fs128.rgba` (ruins).

**Achado 1 — cada valor de `fs_invocations` corresponde a uma imagem
byte-a-byte idêntica.** Capturadas 4 execuções separadas (processos
distintos) que deram `fs_invocations=704`: as 4 imagens RGBA são idênticas
(`sha256sum` igual nas 4:
`181852c41db52c976527d516bd8ab855c5c60d0e4789786c7a5443ceccd056b8`).
Duas execuções com `fs_invocations=544` também deram imagens idênticas
entre si. Isso muda a caracterização do problema: não é ruído aleatório
por pixel, é a seleção de um entre um pequeno número de **resultados
discretos e internamente determinísticos** — algo ainda não identificado
decide qual modo ocorre, mas cada modo em si é 100% reprodutível.

**Achado 2 — a região perdida é sempre um bloco retangular grande, alinhado
a 16 ou 32 pixels, não um gradiente suave.** Mapa de cobertura por linha
(`QUASAR_ROW_MAP=1`, bruto em
[`raw/bigtri-rowmap-fs704.log`](raw/bigtri-rowmap-fs704.log)) e por coluna
(extraído dos RGBA brutos) para `fs=704`:

| Linhas | Colunas cobertas | Colunas perdidas |
| --- | --- | --- |
| 0-7 | 0-63 (tudo) | — |
| 8-15 | 0-31, 48-63 | 32-47 (16px) |
| 16-31 | 0-31 | 32-63 (32px) |
| 32-39 | 0-63 (tudo) | — |
| 40-47 | 16-63 | 0-15 (16px) |
| 48-63 | 32-63 | 0-31 (32px) |

`fs=128` mostra um padrão diferente mas igualmente alinhado a blocos de
16px (só colunas 0-15 nas linhas 0-15, só colunas 16-31 nas linhas 16-31,
nada depois). `fs=544` é `fs=704` com a metade inferior (linhas 40-63)
ainda mais degradada (perde também colunas 32-47 na faixa 40-47, e perde
tudo na faixa 48-63). Nenhum padrão observado quebra o alinhamento de
16px nas fronteiras de coluna.

**Interpretação:** a causa não está na forma do triângulo nem em um
"corte" suave — é a perda ou atraso de blocos de tela inteiros, do
tamanho compatível com os 4 render backends reais deste chip
(`num_rb=4`, `num_se=1`, confirmado via `RADV_DEBUG=info`,
[`raw/radv-debug-info-pre-fix.log`](raw/radv-debug-info-pre-fix.log)).
Não é uma prova de que a causa é "um RB atrasado" — é uma reformulação
bem evidenciada de que a superfície do bug é por região de tela, não por
geometria do desenho, o que redireciona a investigação.

## Parte B: dois bugs reais de `gfx_level` vs `desc_gfx_level` corrigidos

Decodificando `CB_RMI_GL2_CACHE_CONTROL` (offset físico `0x028410`,
confirmado sem remap Titan/MGFX2 via `ac_titan_kmap.h` — não é o erro de
leitura do P6.4) a partir de
`data/devices/SM-S926B/2026-09-23-p68-raster-01/analysis/draw-state-comparison.tsv`:
stock programa `0x00800040`, Quasar (antes do fix) programava
`0x00440044`. Decodificado campo a campo:

| Campo | Stock | Quasar (antes) |
| --- | --- | --- |
| `COLOR_RD_POLICY` | 2 (`UNCACHED_RD`) | 1 (`CACHE_NOA`) |
| `COLOR_WR_POLICY` | 1 | 1 |

Achados no código-fonte (`src/amd/common/ac_cmdbuf.c`,
`gfx10_init_graphics_preamble_state`):

1. **Posição de bits**: `S_028410_COLOR_WR_POLICY_GFX10` usa bits 6:7,
   `S_028410_COLOR_WR_POLICY_GFX11` usa bits 2:3 — posições diferentes,
   não só nomes diferentes. O código escolhia pela `info->gfx_level`
   (mascarado para GFX10_3 neste chip), não pelo hardware de cache real
   (GFX11).
2. **Valor numérico**: `V_02807C_CACHE_NOA_GFX10 = 1` e
   `V_02807C_CACHE_NOA_GFX11 = 2` são valores diferentes no silício real,
   não uma renomeação — e é exatamente a origem do `COLOR_RD_POLICY=1`
   observado no Quasar (bate com a evidência capturada: stock usa 2).

Ambos corrigidos trocando a condição de `info->gfx_level >= GFX11` para
`info->desc_gfx_level >= GFX11` — o mesmo mecanismo já provado no fix de
formato de descritor do P6.6 (`ac_build_gfx10_texture_descriptor`), que
existe exatamente para separar "nível lógico para compatibilidade PM4/CP"
de "nível real do hardware de shader/cache" neste chip híbrido. Patch:
[`0007-p69-cachepolicy-fix.patch`](../../../../quasar/radv-integration/mesa-26.3-devel/p69-cachepolicy-fix-20260924/0007-p69-cachepolicy-fix.patch).

**Resultado do teste**: 10 execuções cada, triângulo pequeno e grande,
processo novo por execução — **REJECTED como causa desta variabilidade**.
Mesma distribuição de valores já conhecida (186/206/312/0 no pequeno;
704/544/0 no grande, 1/10 acerto casual em 1024). `guard_violations=0`
e cópia consistente em todas. Nenhum hang, nenhuma regressão observada.
**Os fixes foram mantidos** — são correções corretas e evidenciadas de um
bug real de encoding (confirmadas por comparação direta de bits contra
`amdgfxregs.h`), só não são a causa deste sintoma específico.

## Parte C: terceira hipótese de sincronização testada — também rejeitada

Decodificando os IBs já capturados em P6.7/P6.8
(`data/devices/SM-S926B/2026-09-22-p62-graphics-capture-01/raw/p67/quasar-run-fs206-decoded.txt`
e `.../stockib-0004-decoded.txt`) evento a evento (tabela `V_028A90_*` em
`amdgfxregs.h`): `radv_cmd_buffer_after_draw()` pede
`RADV_CMD_FLAG_PS_PARTIAL_FLUSH` (drenagem de shader engine, distinto do
par `RELEASE_MEM`+`ACQUIRE_MEM` já testado e rejeitado em P6.8 — aquele é
uma cerca de memória/cache, este é espera de conclusão de todas as waves
de pixel shader), mas esse bit nunca aparece materializado como evento
real (`V_028A90_PS_PARTIAL_FLUSH`, tipo 16) no IB Quasar capturado — só
`FLUSH_AND_INV_CB_META`(46), `FLUSH_AND_INV_CB_PIXEL_DATA`(49) e
`SAMPLE_PIPELINESTAT`(30).

Knob novo `RADV_XCLIPSE_PS_PARTIAL_FLUSH=1` (off por padrão, mesmo padrão
dos knobs P6.7), incluído no patch 0007: emite o evento real logo após o
draw. **Testado, REJECTED** — mesma distribuição conhecida em 10
execuções de cada geometria, sem hang, sem regressão. Mantido como
diagnóstico desligado por padrão.

## O que continua provado e intacto

`copy_mismatch`/`guard_violations=0` (P6.6) e a rejeição do eixo D de
vida útil de contexto (P6.9 parte 1) permanecem válidos. Nenhum código
do ICD além do patch 0007 mudou. `icd_fbflush.so` original permanece
como referência (SHA-256 inalterado).

## O que continua aberto

- Export real de primitivas antes do rasterizador (não capturado por
  nenhuma ferramenta até agora).
- Comandos implícitos do kernel fora do `bo_list`/IB observado.
- Estado interno de binning/tile/cache do silício.
- **Próximo passo já identificado, não testado**: `RADV_XCLIPSE_CBGL2=1`
  / `debug.radv_xclipse_cbgl2` — knob já existente em `radv_queue.c`
  (`radv_xclipse_cb_gl2()`), nunca antes exercitado, que troca a política
  de cache GL2 de CB/DB de STREAM+NOA (atual) para LRU completo.

## Reproduzir

```sh
cd /data/local/tmp/quasar-p65-20260923
# Padrão de blocos (sem os fixes desta parte, qualquer ICD anterior serve):
QUASAR_BIG_TRIANGLE=1 QUASAR_QUERY_PROBE=1 QUASAR_LINEAR_IMAGE=1 QUASAR_ROW_MAP=1 \
  ./gfx/vktri-p68v2 ./icd_fbflush.so gfx/triangle.vert.spv gfx/triangle.frag.spv

# Fixes de cache-policy (patch 0007) + diagnóstico PS_PARTIAL_FLUSH:
RADV_XCLIPSE_PS_PARTIAL_FLUSH=1 QUASAR_QUERY_PROBE=1 \
  ./gfx/vktri-p68v2 ./icd_cachenoa.so gfx/triangle.vert.spv gfx/triangle.frag.spv
```
