# Auditoria de layout de registradores: Xclipse 940 (MGFX2) vs GFX10.3/GFX11 — 2026-09-27

**Status: ANÁLISE ESTÁTICA, NÃO TESTADA NO APARELHO.** Nenhuma afirmação
abaixo é comportamento medido no S926B. Cada correção proposta está atrás de
um knob desligado por padrão (patch `0009`) e tem teste A/B pronto em
[`p69c-register-layout-20260927/`](../radv-integration/mesa-26.3-devel/p69c-register-layout-20260927/).

> **Medido depois, no SM-S721B (2026-09-27):** `RSRC4GS=11` e `RMILAYOUT=10`,
> sempre sobre o fix CVC, 10/10 em cada geometria — sem regressão e sem efeito
> mensurável no triângulo ([P6.9c](../../data/devices/SM-S721B/2026-09-27-p69c-01/RESULTS.md)).
> `RMILAYOUT` passou a padrão no patch 0016 (2026-10-01, SM-S926B): o valor
> capturado é `0x00800040`, igual ao stock, e a regressão do achado 1 saiu do
> driver ([resultados](../../data/devices/SM-S926B/2026-10-01-p71b-confirm-01/RESULTS.md)).
> `RSRC4GS` segue desligado. O `CB_COLOR_ATTRIB` Samsung para MSAA foi
> corrigido em 0013 (Nível 1).

## Por que esta auditoria

Três bugs de encoding já apareceram um a um no aparelho, todos da mesma
classe (código escolhendo layout por `gfx_level`, mascarado `GFX10_3`):
formato do descritor de textura (P6.6) e dois em `CB_RMI_GL2_CACHE_CONTROL`
(P6.9). A correção adotada foi sempre "o hardware real é GFX11, usar
`desc_gfx_level`". Esta auditoria verifica essa premissa registro a registro,
contra a única fonte de layout específica do 940 disponível: o kernel do
próprio aparelho.

## Método

Para cada registro presente nas três fontes, e para cada campo cuja máscara
difere entre GFX10.3 e GFX11 no Mesa, qual das duas o 940 segue:

| Fonte | Arquivo | SHA-256 |
| --- | --- | --- |
| Layout do 940 | `vendor/SM-S926B-opensource/.../asic_reg/gc/gc_10_4_0_sh_mask_m2.h` | `7014D10C…1B1D` |
| Offsets do 940 | `.../gc_10_4_0_offset_m2.h` | `8C2B9790…6353` |
| GFX10.3 / GFX11 | Mesa `e1f3f372` `src/amd/registers/gfx103.json`, `gfx11.json` | tarball `D12C9187…DC3E` |

Ferramenta: [`quasar/scripts/audit-register-layout.ps1`](../scripts/audit-register-layout.ps1).
Saída completa: [`register-layout-audit-20260927/`](register-layout-audit-20260927/)
(`field-layout.tsv`, `register-summary.tsv`, `enum-value-diffs.tsv`).

Resultado bruto: 4480 registros no header Samsung; 173 com layout diferente
entre GFX10.3 e GFX11; nesses, **192 campos seguem GFX11, 305 seguem GFX10.3
e 59 não seguem nenhum dos dois** (layout Samsung próprio).

A auditoria compara **máscaras**, não semântica nem valores de enum (o header
Samsung não traz enums). Um header não prova comportamento; ele diz onde o
hardware espera cada campo.

## Conclusão principal

O 940 **não** é uniformemente "núcleo GFX11 atrás de CP GFX10.3". É híbrido
**por registro**:

| Bloco | Layout no 940 |
| --- | --- |
| `CB_COLORn_INFO`, `CB_COLORn_ATTRIB3`, `CB_RMI_GL2_CACHE_CONTROL` | GFX10.3 |
| `CB_COLORn_ATTRIB` | próprio Samsung (nem GFX10.3 nem GFX11) |
| `SPI_SHADER_PGM_RSRC4_{PS,GS,HS}`, `COMPUTE_PGM_RSRC3`, `SPI_SHADER_PGM_RSRC3_PS` | GFX11 |
| `CP_EOP_DONE_EVENT_CNTL` (GCR 13 bits, `GLK_INV`, `PWS_ENABLE`) | GFX11 |
| `DB_RENDER_OVERRIDE2`, `DB_SHADER_CONTROL` | misto |

E no mesmo registro pode ser misto: em `CB_RMI_GL2_CACHE_CONTROL` as
**posições** são GFX10.3, mas o stock escreve o **valor** "no-allocate" de GFX11
(2). Portanto `desc_gfx_level` não é critério suficiente: antes de trocar um
layout, consultar `field-layout.tsv` para aquele registro.

## Achados, por prioridade

### 1. Regressão: posições de bits do fix #1 de P6.9 (`CB_RMI_GL2_CACHE_CONTROL`)

| Campo | GFX10.3 | GFX11 | **940** |
| --- | --- | --- | --- |
| `COLOR_WR_POLICY` | 7:6 | 3:2 | **7:6** |
| `DCC_WR_POLICY` | 5:4 | 1:0 | **5:4** |
| `FMASK_WR_POLICY` | 3:2 | — | **3:2** |
| `CMASK_WR_POLICY` | 1:0 | — | **1:0** |

Duas fontes independentes concordam: o header e a captura stock de P6.8
(`0x00800040`: bit 6 = `COLOR_WR` 1 em 7:6; em layout GFX11 o bit 6 não existe).
O código atual (ramo `desc_gfx_level >= GFX11`) emite `0x00880004`: o
`COLOR_WR_POLICY` real fica 0 (LRU) e o valor vai para `FMASK_WR_POLICY`.
O **fix #2** (valor `COLOR_RD_POLICY`=2) está certo: bate com o stock.

P6.9 validou o fix #1 contra `amdgfxregs.h`, que é o layout AMD, não o do 940.
Ele não mudou o sintoma, então a regressão não explica a variabilidade; é
correção de encoding.

**Proposta:** `RADV_XCLIPSE_RMILAYOUT=10` (patch `0009`) emite posições GFX10
com os valores atuais → `0x00800040`, idêntico ao stock com 4 RBs. Se o A/B não
mostrar regressão, tornar padrão e remover o ramo de posições GFX11.

### 2. `SPI_SHADER_PGM_RSRC4_GS` com layout GFX10.3 num registro GFX11

No 940: `CU_EN` é só o bit 0; bits 1–13 `RESERVED`; bit 14 `PH_THROTTLE_EN`;
bit 15 `SPI_THROTTLE_EN`; `SPI_SHADER_LATE_ALLOC_GS` 22:16. O RADV escreve
`CU_EN_GFX10(0xffff)` (`radv_shader.c`, ramos NGG e GS legado, escolhidos por
`gfx_level`). Capturado em P6.8: **`0x003cffff`**, ou seja, reservados e os dois
throttles ligados na etapa GS, que é por onde passa o NGG do triângulo. Valor
esperado no layout do 940: `0x003c0001`.

Não há evidência de que isso cause a perda de blocos de P6.7–P6.9, mas é a
etapa pré-rasterizador e o valor é inválido para o hardware. **Proposta:**
`RADV_XCLIPSE_RSRC4GS=11` (patch `0009`). `INST_PREF_SIZE` continua 0 (não
medido).

### 3. Bloco CVC e `PA_SC_TILE_STEERING_OVERRIDE` nunca inicializados

Não vem da diferença de layout, mas do mesmo header: os dwords de contexto
`0xdd..0xe3` são o bloco Samsung `CVC_*` (binning com buffer de visibilidade e
`ALLOW_SKIP_BIN`), que o decoder de P6.8 chamava `PA_SC_CLIPRECT_*_EXT`/`UNNAMED`.
O stock zera todos no preâmbulo; o Quasar nunca os escreve. Detalhe e hipótese
sobre a variabilidade de `fs_invocations` no
[README do P6.9c](../radv-integration/mesa-26.3-devel/p69c-register-layout-20260927/README.md).
**Proposta:** `RADV_XCLIPSE_CVCINIT=1` (patches `0008`+`0009`).

### 4. `CB_COLORn_ATTRIB`: layout Samsung (afeta P8 — blending e MSAA)

| Campo | GFX10.3 | GFX11 | **940** |
| --- | --- | --- | --- |
| `NUM_SAMPLES` | 14:12 | — | **2:0** |
| `NUM_FRAGMENTS` | 16:15 | 1:0 | **4:3** |
| `FORCE_DST_ALPHA_1` | 17 | 2 | **5** |
| `DISABLE_FMASK_NOFETCH_OPT` | 18 | — | **6** |
| `LIMIT_COLOR_FETCH_TO_256B_MAX` | 19 | 4 | **7** |

Em `ac_init_gfx10_cb_surface()`:

- **Single-sample** usa GFX6/GFX10.3: `FORCE_DST_ALPHA_1` vai para o bit 17,
  que não existe no 940. Formatos sem alfa (RGBX, `B8G8R8X8`) com fatores de
  blend `DST_ALPHA` vão falhar. O triângulo atual não é afetado (RGBA8,
  `force_dst_alpha_1=0` → registro 0, como o stock).
- **MSAA** usa o ramo do 920 (layout GFX11 + bit 4). Com o layout do 940:
  4x dá `0x12` = 4 amostras/4 fragmentos, **certo por coincidência**; 2x dá
  `0x11` = 2 amostras/**4** fragmentos; 8x dá `0x13` = 8 amostras/**4**
  fragmentos; `FORCE_DST_ALPHA_1` cai em `NUM_SAMPLES`.

**Proposta (não implementada):** para o 940,
`NUM_SAMPLES | NUM_FRAGMENTS << 3 | FORCE_DST_ALPHA_1 << 5`. Medir com
MSAA 2x/4x/8x e um alvo RGBX com blend `DST_ALPHA` antes de promover.

### 5. Comentário obsoleto em `ac_descriptors.c` (`ac_init_gfx10_cb_surface`)

O comentário do P6.3 afirma que o CB lê `CB_COLOR_INFO.FORMAT` em layout GFX11.
O header diz GFX10.3 (`FORMAT` 6:2, `ENDIAN` presente), e é o que o código emite.
A troca de bytes daquele momento foi explicada depois pelos bits do EXP (P6.5).
Corrigir o comentário para não induzir a mesma troca no futuro.

### 6. Campos GFX11 que o RADV deixa em 0 no 940 (inofensivos hoje)

`INST_PREF_SIZE` e `IMAGE_OP` em `SPI_SHADER_PGM_RSRC4_{PS,GS,HS}` e
`COMPUTE_PGM_RSRC3`; `LDS_GROUP_SIZE` em `SPI_SHADER_PGM_RSRC3_PS`;
`SPI_PS_IN_CONTROL.PARAM_GEN`; `DB_RENDER_OVERRIDE2.DISABLE_NOZ`. Zero é o
default seguro. `INST_PREF_SIZE` é oportunidade de desempenho depois; `PARAM_GEN`
volta a importar com point sprites.

### 7. `CP_EOP_DONE_EVENT_CNTL` segue GFX11

`GCR_CNTL` de 13 bits, `GLK_INV`, `PWS_ENABLE`. Relevante para o encoding de
flush/invalidate em `RELEASE_MEM`. O par stock `RELEASE_MEM`+`ACQUIRE_MEM` já
testado em P6.8 não mudou o sintoma. Revisar quando aparecer bug de coerência de
cache.

### 8. Valores de enum que diferem entre GFX10.3 e GFX11 (não decidíveis pelo header)

| Enum | Entradas | Onde importa |
| --- | --- | --- |
| `BlendOp` | `CONSTANT_*`, `SRC1_*` (13→11 etc.) | blend com cor constante e dual-source (P8) |
| `CBMode` | `CB_DCC_DECOMPRESS` 6→3 | descompressão DCC (meta) |
| `VGT_GS_OUTPRIM_TYPE` | `RECTLIST` 3→4 | operações meta com rect list |
| `ReadPolicy` / `WritePolicy` | `CACHE_NOA` 1→2, `CACHE_BYPASS` 2→3 | políticas de cache |

O item 1 mostra que o 940 mistura posições de uma geração com valores da outra,
então cada enum precisa de uma medição: um teste de blend com cor constante e
dual-source, uma descompressão DCC e um blit via rect list, cada um comparado
com o stock.

## Reproduzir

```powershell
# Mesa e1f3f372 extraído (sem git: tarball) em <mesa>
./quasar/scripts/audit-register-layout.ps1 `
  -MesaRegisters <mesa>/src/amd/registers `
  -SamsungMask vendor/SM-S926B-opensource/SM-S926B_16_Opensource/Kernel/kernel/drivers/gpu/drm/samsung/gpu/include/asic_reg/gc/gc_10_4_0_sh_mask_m2.h `
  -OutDir <saida>
```

Leva ~10 s e deve reproduzir os três TSV desta pasta.
