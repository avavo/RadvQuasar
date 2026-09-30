# P6.9c–f — CVC, layout de registradores, heap e export de cor (2026-09-27)

## Série completa desta pasta (aplicar depois de 0001..0007 e copiar o header daqui)

| Patch | O quê | Estado no SM-S721B |
| --- | --- | --- |
| `0008` | +8 entradas (CVC, tile steering) em `radv_xclipse_ctxinit_940.h` | PROVEN |
| `0009` | knobs `CVCINIT`, `RSRC4GS`, `RMILAYOUT` (off por padrão) | CVC PROVEN; os outros dois sem regressão |
| `0010` | `CVCINIT` ligado por padrão | PROVEN (50/50) |
| `0011` | preâmbulo PM4 dimensionado para a tabela (overflow de heap de 689 dwords) | PROVEN (malloc_debug limpo) |
| `0012` | no 940, formatos 16-bit ABGR exportados como `32_ABGR` (`RADV_XCLIPSE_COLOR32`) | PROVEN (cor idêntica ao stock) |

ICD resultante `icd_p69f.so` (`build-manifest-20260927-p69f.json`). Resultados:
[`2026-09-27-p69f-01/RESULTS.md`](../../../../data/devices/SM-S721B/2026-09-27-p69f-01/RESULTS.md).
Scripts de aparelho: `seq-p69c.sh` (ordem controlada), `shade-probe.sh`, `colorexp-probe.sh`,
`test-{p6,abi}-device-teardown.sh` (só para ICDs anteriores a 0011), `adbshim.sh`.

## Histórico: P6.9c

**Status (2026-09-27): CVC PROVEN no SM-S721B** — com `RADV_XCLIPSE_CVCINIT=1`
o triângulo sai correto em 143/143 execuções, contra 50/67 sem ele; os modos de
falha sem o fix são as assinaturas de P6.7–P6.9. `RSRC4GS` e `RMILAYOUT`: sem
regressão sobre o CVC (10/10 cada geometria), sem efeito no sintoma. Pendente:
confirmar no SM-S926B e rodar a regressão compute P5.2. Os três knobs continuam
desligados por padrão. Resultados:
[`data/devices/SM-S721B/2026-09-27-p69c-01/RESULTS.md`](../../../../data/devices/SM-S721B/2026-09-27-p69c-01/RESULTS.md).

Origem: [auditoria de layout de registradores](../../../docs/register-layout-audit-20260927.md),
que cruza o header do kernel do 940 (`gc_10_4_0_sh_mask_m2.h`) com GFX10.3/GFX11.

## Os três experimentos

| Knob (env / propriedade) | O que muda | Evidência |
| --- | --- | --- |
| `RADV_XCLIPSE_CVCINIT=1` / `debug.radv_xclipse_cvcinit` | Zera `PA_SC_TILE_STEERING_OVERRIDE` e o bloco CVC (`0x028374..0x02838C`) no ctx init | Stock zera os 8 no preâmbulo; Quasar nunca os escreve |
| `RADV_XCLIPSE_RSRC4GS=11` / `debug.radv_xclipse_rsrc4gs` | `SPI_SHADER_PGM_RSRC4_GS` com `CU_EN` de 1 bit: `0x003cffff` → `0x003c0001` | Header do 940: layout GFX11; captura P6.8: `0x003cffff` |
| `RADV_XCLIPSE_RMILAYOUT=10` / `debug.radv_xclipse_rmilayout` | `CB_RMI_GL2_CACHE_CONTROL` com posições GFX10: `0x00880004` → `0x00800040` | Header do 940 + captura stock `0x00800040` |

### 1. Bloco CVC — hipótese para a variabilidade de `fs_invocations`

No kernel do S926B (`gc_10_4_0_offset_m2.h`), os dwords de contexto
`0xdd..0xe3` não são os `PA_SC_CLIPRECT_*_EXT` que o decoder P6.8 mostrava:

| Byte | Nome real no 940 | Nome no decoder P6.8 |
| --- | --- | --- |
| `0x02835C` | `PA_SC_TILE_STEERING_OVERRIDE` | igual |
| `0x028374` | **`CVC_CNTL`** | `PA_SC_CLIPRECT_0_EXT` |
| `0x028378` | `CVC_CNTL_2` | `PA_SC_CLIPRECT_1_EXT` |
| `0x02837C` | `CVC_VIZ_CNTL` | `PA_SC_CLIPRECT_2_EXT` |
| `0x028380` | `CVC_VIZ_CNTL_2` | `PA_SC_CLIPRECT_3_EXT` |
| `0x028384` | `CVC_VIZ_OVERRIDE` | `UNNAMED` |
| `0x028388` | `CVC_VIZ_BUFFER_BASE_HI` | `UNNAMED` |
| `0x02838C` | `CVC_VIZ_BUFFER_BASE_LO` | `UNNAMED` |

`CVC_*` é exclusivo Samsung. Campos de `CVC_CNTL` (`gc_10_4_0_sh_mask_m2.h`):
`OP_MODE` 1:0, `BIN_SIZE_X/Y`, `BIN_COUNT_X/Y`, **`ALLOW_SKIP_BIN` 24**,
`ENABLE_EARLY_TERMINATION` 25, `PINGPONG_ENABLE` 31. Binning com buffer de
visibilidade e um bit que permite **pular bins inteiros**.

Captura P6.8 (`2026-09-23-p68-raster-01/analysis/writes-physical.tsv`):
o stock zera os sete registros CVC num único `SET_CONTEXT_REG`
(`stock-01-0000`, dw `0x012f`) e `PA_SC_TILE_STEERING_OVERRIDE` (dw `0x00cf`);
por draw escreve `CVC_CNTL=0x81000000` (`PINGPONG_ENABLE|ALLOW_SKIP_BIN`,
`OP_MODE=0`) e `CVC_VIZ_OVERRIDE=0`. O Quasar não escreve nenhum dos oito.
`radv_xclipse_ctx_init_940[]` veio de `clearstate_gfx10.h`, que não tem esses
dwords, e o remap MGFX2 não os move.

Com `CLEAR_STATE` inerte em MGFX, o Quasar herda o estado CVC deixado pelo
último cliente da GPU (o SurfaceFlinger renderiza o tempo todo pelo driver
stock). Isso bate com as quatro observações sem causa de P6.7–P6.9:

1. perda de **blocos retangulares alinhados a 16/32 px** (bins pulados);
2. **poucos modos discretos**, cada um byte a byte determinístico;
3. **o mesmo CB reenviado varia** e **contexto novo não ajuda** (estado vindo
   de fora do processo, entre submits);
4. P6.3: inicializar registros de contexto já tinha mudado `fs=0` para `206`.

É argumento, não prova: `OP_MODE=0` pode significar CVC desligado, e então o
estado residual só pesa se o SurfaceFlinger ligar o CVC. Se zerar não bastar,
o próximo passo é replicar também o `CVC_CNTL=0x81000000` por draw do stock.

### 2. `SPI_SHADER_PGM_RSRC4_GS`

No 940, `CU_EN` é só o bit 0; bits 1–13 são `RESERVED` e 14/15 são
`PH_THROTTLE_EN`/`SPI_THROTTLE_EN`. O RADV escolhe por `gfx_level` e escreve
`CU_EN_GFX10(0xffff)`, ligando todos eles na etapa GS por onde passa o NGG do
triângulo (`0x003cffff` na captura). Com o knob: `0x003c0001`. Não há
evidência de que isso cause a variabilidade; é encoding inválido na etapa
pré-rasterizador.

### 3. Posições de bits do fix #1 de P6.9

O header do 940 mantém `CB_RMI_GL2_CACHE_CONTROL` nas posições GFX10
(`COLOR_WR_POLICY` 7:6), e a captura stock `0x00800040` concorda. O ramo P6.9
emite `0x00880004`: `COLOR_WR` real em 0 (LRU) e o valor em `FMASK_WR_POLICY`.
Com o knob: `0x00800040`, idêntico ao stock. O fix #2 (valor 2) é mantido. P6.9
já mostrou que isso não é a causa da variabilidade; aqui é correção de encoding.

## Arquivos

| Arquivo | Conteúdo |
| --- | --- |
| `radv_xclipse_ctxinit_940.h` | Tabela P6.3 + 8 entradas "stock preamble" (632 no total, crescente, sem duplicatas) |
| `0008-p69c-cvc-init.patch` | Diff dessa tabela contra a de `p63-in-progress-20260922/` |
| `0009-p69c-register-layout-knobs.patch` | Os três knobs: `ac_gpu_info.{h,c}`, `ac_cmdbuf.c`, `radv_shader.c`, `radv_queue.c` (+63/−4) |
| `run-p69c-ab.sh` | A/B no aparelho |

O ICD imprime uma linha em stderr na criação do dispositivo:
`amdgpu: Xclipse 940 P6.9c cvc_init=… rsrc4_gs_gfx11=… rmi_vendor_layout=…`.
Não usa `RADV_LOGI` porque isso exige `RADV_XCLIPSE_LOG=2`, cujo trace por draw
muda a temporização.

## Build

Sobre um worktree limpo de `e1f3f372c4a661cd0e71a0cdafc4d469d56ecf35`:

1. aplicar `0001-xclipse940-quasar.patch`,
   `p63-in-progress-20260922/0002-p63-ctxinit940-BREAKTHROUGH.patch` e `0003`
   a `0007`, nessa ordem;
2. copiar **o header desta pasta** para
   `src/amd/vulkan/radv_xclipse_ctxinit_940.h` (equivalente: copiar o de p63 e
   aplicar `0008`);
3. aplicar `0009-p69c-register-layout-knobs.patch`;
4. compilar com as opções do `icd_cachenoa.so` (`libdrm:default_library=static`,
   `b_ndebug=true`) e salvar como `icd_p69c.so`.

## Teste no aparelho

```sh
adb push run-p69c-ab.sh icd_p69c.so /data/local/tmp/quasar-p65-20260923/
adb shell 'cd /data/local/tmp/quasar-p65-20260923 && sh run-p69c-ab.sh ./icd_cachenoa.so ./icd_p69c.so 10'
```

Seis configurações intercaladas (`ref`, `off`, `cvc`, `rsrc4`, `rmi`, `all`),
triângulos pequeno e grande, 10 execuções cada, processo novo por execução,
cache de shader desligado. Saída: logs, `results.tsv` (com a linha de knobs
que o ICD realmente leu), `summary.txt` e SHA-256 dos ICDs e do harness.

| Resultado | Classificação |
| --- | --- |
| `off` difere de `ref` | **Build inválido**: os knobs deveriam vir desligados. Parar |
| Linha de knobs não bate com a configuração | Amostra inválida (propriedade `debug.radv_xclipse_*` esquecida?) |
| `cvc` ou `all`: 10/10 `fs=1152` (pequeno) e `fs=1024` (grande), `first_triangle=PASS` | **CONFIRMADA** para o knob responsável |
| Distribuição muda mas não chega a 10/10 | Parcial: replicar `CVC_CNTL=0x81000000` por draw |
| Mesma distribuição de `ref` | **REJEITADA** como causa da variabilidade |
| `rsrc4`/`rmi` sem mudança e sem regressão | Correção de encoding aceitável; promover a padrão numa sessão própria |
| Hang ou regressão | Reverter aquele knob; registrar como em P6.7 |

Em qualquer caso, rodar de novo a matriz compute P5.2 com o `icd_p69c.so`.

## Variante SM-S721B (Galaxy S24 FE), build no Windows sem git

Build feito em 2026-09-27 com `build-p69c-windows.ps1` (NDK r29, meson 1.12.1,
glslang 16.6.0 com o SHA-256 revisado). Manifesto: `build-manifest-20260927-windows.json`.

| Artefato | SHA-256 |
| --- | --- |
| `icd_ref.so` (0001..0007, header P6.3) | `B723A35641CBFB17F6BC498EC23AB5AD233698C0E4FA4CCBC5BF1755CCBA1187` |
| `icd_p69c.so` (+0008 +0009) | `EDDB637E92937BA96F9266D3BD602AC2AA04691938393C294880693E2F1A5731` |
| `vktri` (`vk-triangle-offscreen.c` atual) | `4BDF4EC1DBE8946EB833A08AC430E089799B97F3E87F0B338C630FC46C7CF4D8` |

O primeiro build produziu dois ICDs idênticos: `Copy-Item` preserva o mtime e o
ninja não recompilou a variante p69c. Corrigido no script (toca os arquivos e
recusa terminar se os dois hashes coincidirem); os hashes acima são do build
corrigido (197 objetos recompilados, 0 warnings). `icd_ref.so` não contém
nenhuma string P6.9c; `icd_p69c.so` contém os três knobs.

No S721B não existe o baseline P6.9 (medido no S926B), por isso o script inclui
`stock` (driver Samsung, controle positivo) e `ref`. Execução a partir do PC:

```powershell
# 1. prova curta: stock + off, 1 iteração
./run-s721b.ps1 -SmokeOnly
# 2. completa: stock ref off cvc rsrc4 rmi all, 2 geometrias, N=10
./run-s721b.ps1
```

`run-s721b.ps1` recusa aparelhos que não sejam SM-S721B/`s5e9945` e confere o
acesso a `/dev/dri/renderD128`, o SHA-256 de cada arquivo depois do push e grava
os resultados em `data/devices/SM-S721B/2026-09-27-p69c-01/`.
A matriz compute P5.2 não está incluída nesta rodada.
