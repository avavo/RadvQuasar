# P6.9e/f — heap corrompido e export de cor: causas encontradas e corrigidas (SM-S721B, 2026-09-27)

**Classificação: PROVEN no SM-S721B.** Mesmo aparelho e método de
`../2026-09-27-p69c-01/RESULTS.md`. ICD final `icd_p69f.so` SHA-256
`b68731c109236d37a064968533d07762e6b83ba5951b04d9dbf6b1c9a1fd51af` = série 0001..0010 +
**0011** (heap) + **0012** (export de cor). Sem nenhuma variável de ambiente:

| Verificação | Resultado |
| --- | --- |
| Triângulo, pares `stock → p69f` | pequeno 10/10, grande 10/10 |
| `const4` / `gradient` / `varying` / `triangle` vs stock, tela inteira, RGBA | **0 pixels diferentes** em 12/12 comparações |
| Triângulo sob `malloc_debug` (`guard free_track backtrace`) | 5/5 PASS, 0 relatórios |
| Matriz ABI, **script original** | `pass=9 unsupported=3 fail=0` (= S926B P5.2) |
| Matriz P6, **script original** | `pass=35 unsupported=2 fail=0` (= S926B P5.2) |

Brutos: `raw/p69f-color-*`, `abi-matrix-p69f.log`, `p6-matrix-p69f.log`; investigação em
`../2026-09-27-p69e-01/raw/`.

## 1. Heap: o preâmbulo gráfico estourava seu buffer em 689 dwords

Sintomas no S721B (Android 16): `free(0x2a9)` em `ac_destroy_perfcounters` (SIGABRT) e
SPIR-V com o número mágico sobrescrito ao criar o pipeline (SIGSEGV em `vtn_log`).

`LIBC_DEBUG_MALLOC_OPTIONS='guard free_track=200 backtrace=16'` em 20 execuções de `vkl`:
**20/20 com a guarda traseira de uma alocação de 2080 bytes sobrescrita**, sempre no mesmo
ponto (`vkCreateDevice` → `radv_create_gfx_preamble` → `radv_emit_graphics`,
`radv_queue.c:957`). Os pcs do malloc_debug são offsets de arquivo: o segmento executável
do ICD tem vaddr = offset + `0x4000`, sem isso a simbolização dá funções absurdas.

2080 = cabeçalho + `pm4[64]` + 4 × (512 − 64): o `ac_pm4_state` de `radv_emit_graphics`,
criado com 512 dwords. A tabela de ctx init do 940 (P6.3) é emitida nele; `ac_pm4` só
checa limite com `assert()`, removido por `b_ndebug=true`. Medido com o fix:
**o preâmbulo usa 1201 dwords** → 689 dwords (2,7 KiB) escritos além do buffer em todo
`vkCreateDevice` desde P6.3. `0x2a9` é um offset de registro de `SET_CONTEXT_REG` que foi
parar num ponteiro. O 530 (tabela de 535 entradas) tem o mesmo defeito.

Fix `0011`: `512 + 3 × max(tabelas)` dwords (pior caso: um pacote de 3 dwords por entrada),
linha `amdgpu: Xclipse graphics preamble N/M PM4 dwords` em stderr e aviso se `ndw > max_dw`.

## 2. Export de cor: o 940 só lê o primeiro VGPR de um export 16-bit empacotado

Sonda de sombreamento: com `gl_FragCoord` ou varying na cor, o Quasar saía errado (R e B
sempre 0). Captura com `tools/android-amdgpu-ib-capture.c` (`QUASAR_IB_CAPTURE_BOS=1`) e
`quasar/scripts/pm4-state-diff.py` (estado final por endereço físico, stock vs Quasar):

- `SPI_SHADER_COL_FORMAT = 4` (FP16_ABGR) **nos dois**;
- stock exporta **4 × f32 sem empacotar**: `EXP f8b0180f` (VM, bits 20/21/23);
- ACO exporta RG/BA **empacotados em 2 VGPRs** (estilo GFX11): `EXP f830080f`;
- as entradas diferem (`SPI_PS_INPUT_ENA` stock `0x302` POS_X/Y_FLOAT, ACO `0x8080`
  POS_FIXED_PT), mas isso se mostrou **correto**, veja abaixo.

`const4.frag` = `(0.25, 0.5, 0.75, 1.0)`, esperado `40 80 bf ff`:

| Configuração | Pixel |
| --- | --- |
| stock | `40 80 bf ff` |
| ACO, sem bits extras | `40 80 40 80` — a segunda metade copia a primeira |
| ACO, bits 20+21 (P6.5) | `40 80 00 ff` — B forçado a 0, A a 1 |

Varredura de bits do EXP 10 e 12..23, sozinhos e em combinações (`colorexp-probe.sh`,
`../2026-09-27-p69e-01/raw/p69e-sweep-*`): nenhum faz o
hardware ler o segundo VGPR; os bits 19..23 mudam formato/rota das metades. **O "fix" de
P6.5 nunca fez o v1 ser lido: forçava B=0/A=1, que por acaso era o vermelho.** Em
`aco_ir.cpp` o `gfx10_export_encoding` do 920 é calculado mas não é usado em lugar nenhum
do assembler.

Fix `0012`: no 940 (`radv_compiler_info.hw.xclipse940`, novo, entra na chave de cache),
`radv_choose_spi_color_format()` troca os formatos 16-bit empacotados (FP16/UNORM16/SNORM16/
UINT16/SINT16_ABGR) por `32_ABGR`: o ACO exporta quatro canais sem empacotar e o registro
diz `32_ABGR`. `RADV_XCLIPSE_COLOR32=0` volta ao upstream; `=2` (experimento) escreve
`FP16_ABGR` no registro como o stock e só funciona com o bit 23 no EXP.

Com o modo padrão, `const4`, `gradient`, `varying` e o triângulo vermelho ficam **byte a byte
iguais ao stock**, e os bits 20+21 de P6.5 deixam de ser necessários (máscara `0x0` também
passa). Só FP16_ABGR foi medido; os outros formatos seguem pelo mesmo mecanismo do ACO.

## Correções de leitura

- P6.5: bits 20+21 não eram o export de cor, eram um override de B/A. Continuam no default
  de `RADV_XCLIPSE_COLOREXP_BITS` (inofensivos com `32_ABGR`); podem sair numa sessão própria.
- P6.9d: os crashes "de CPU" e as falhas aleatórias das matrizes compute eram o overflow do
  preâmbulo; com `0011` os scripts originais passam sem tolerância nenhuma.
- `fs_invocations` com cor constante continua ~1/4 (`312`/`1024`): otimização com saída
  constante, a imagem é idêntica ao stock.

## Pendências

- Confirmar tudo no SM-S926B.
- Blend, MSAA, RGBX (`CB_COLOR_ATTRIB` Samsung, auditoria) — ainda não testados.
- Remover os bits 20+21 do default do ACO e o `gfx10_export_encoding` morto.
