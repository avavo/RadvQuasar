# Mapa de portabilidade Xclipse 530 / 920 a partir do Quasar 940 (2026-10-02)

Objetivo: o menor caminho para levar o que o Quasar já resolveu no 940 para o 530 e o 920, sem
repetir experimentos já fechados e sem tocar o caminho estável do 940. Não há 530 nem 920 neste
laboratório: tudo abaixo é **SOURCE**, **CAPTURED** (binários/capturas de terceiros) ou
**INFERRED**, salvo o que é do próprio 940 (**MEASURED**).

Fontes:
- kernel SM-S926B no repositório (`vendor/…`);
- kernel SM-A556B (Exynos 1480 / Xclipse 530), extraído de
  `Documents/xclipse/kernels/1480 kernel/SM-A556B_EUR_16_Opensource.zip`;
- JimVulkan `a541db3` ([comparação](jimvulkan-xclipse-comparison.md));
- drivers Samsung extraídos por terceiros (`Documents/xclipse/drivers/*.zip`, "extracted by
  Alvaro", atribuição preservada, sem redistribuição).

## 1. Mapa arquitetural

| | Xclipse 920 | Xclipse 530 | Xclipse 940 |
| --- | --- | --- | --- |
| SoC | s5e9925 (Exynos 2200); JimVulkan aceita também s5e9935 | s5e8845 (Exynos 1480, Galaxy A55) | s5e9945 (Exynos 2400) |
| chip_rev | `0x00600201` (SOURCE, JimVulkan) | `0x01300100` (SOURCE, JimVulkan) | `0x02600200` (MEASURED) |
| Variante sgpu | MGFX0: gen 0, mod 0x60 | MGFX1_MID: gen 1, mod 0x30 | MGFX2: gen 2, mod 0x60 |
| Família de kernel | 144 (VGH) (SOURCE, JimVulkan) | 147 (MGFX) (SOURCE, JimVulkan) | 147 (MEASURED) |
| Codinome | VOYAGER (JimVulkan) | TITAN (JimVulkan) | MAGELLAN (nome do Quasar) |
| IP no blob `gpu_info` | 10.3 | "40.1" | "40.1" |
| SE × SH × CU/SH | 1 × 1 × 6 = **6 CU** | 1 × 1 × 2 = **2 CU** | 1 × 2 × 6 = **12 CU** |
| RB por SE / TCC | 3 / 4 | 1 / 1 | 4 / 4 |
| Parameter cache / packers por SC | 1024 / 3 | 512 / 1 | 512 / 4 |
| Wave / LDS | wave32, 64 KB | wave32, 64 KB | wave32, 64 KB |
| PCI ID | `0x73A0` (SOURCE) | `0x73A0` (SOURCE) | `0x73A0` (MEASURED) |
| ISA | GFX11 (`gfx11_shader_core`, SOURCE) | GFX11 (SOURCE) | GFX11 (MEASURED) |
| CP / registradores | GFX10.3 | GFX10.3 + mapa MGFX | GFX10.3 + mapa MGFX (MEASURED) |
| Driver Samsung | `34f41906…` (pacote S711B) | `ed05450d…` (pacote A556E) | `34f41906…` instalado no S926B (MEASURED) e no pacote S926B (CAPTURED) |

As linhas SE/SH/CU/RB/TCC vêm dos blobs `vangogh_lite_{m0,m1_mid,m2}_gpu_info.h` do sgpu, no
formato `gpu_info` do amdgpu. A seleção é `AMDGPU_IS_MGFX*` em `amdgpu_device.c` (SOURCE). O
binário userspace da Samsung é **o mesmo** para 920 e 940 (mesmo SHA-256): a escolha por chip
acontece em tempo de execução (CAPTURED/MEASURED).

## 2. Kernel e UAPI

| Item | 530 (A556B) × 940 (S926B) | Rótulo |
| --- | --- | --- |
| Driver sgpu | mesmo código: 227 × 231 arquivos; os 4 extras do 940 são profiler v2 | SOURCE |
| UAPI `sgpu_drm.h` | idêntica exceto `AMDGPU_IB_FLAG_SBWC_YUVWRAP_FLUSH` (1<<11), só 940 | SOURCE |
| `amdgpu_drm.h` | idêntica | SOURCE |
| CS ioctl | 940 valida o tamanho do chunk IB; o resto igual | SOURCE |
| Timeout de job, TDR, BPMD | iguais (5000 ms GFX na fonte) | SOURCE |
| HQM `gpu_info` | 530: timeout e page fault **não** incrementam `GTO_S`/`GPF_S` | SOURCE |
| Registro de page fault por fd (`SGPU_INFO_GPU_PAGE_FAULTS`) | igual | SOURCE |
| GMR swap (`sgpu_swap`) | igual | SOURCE |
| 920 | kernel não disponível localmente; JimVulkan descreve DRM 3.40, a mesma família de fork | INFERRED |

Consequência **INFERRED a partir de SOURCE**: winsys, submissão, sync e telemetria diag3 são
candidatos a reuso no 530 sem mudança da UAPI examinada. Isso não demonstra funcionamento,
identidade do kernel instalado nem ausência de outras diferenças. `gpu_info` não serve como
sinal de timeout/fault no 530 segundo essas fontes; confirmar as demais consultas no aparelho.

## 3. Mapa de registradores

Comparação mecânica dos três headers que o próprio kernel traz (`gc_10_4_0_{offset,sh_mask}.h`,
`_m1.h`, `_m2.h`; idênticos nos dois kernels), com
[`compare-xclipse-regmaps.py`](../../quasar/scripts/compare-xclipse-regmaps.py). Saída:
[`quasar/docs/xclipse-regmaps-20261002/`](../../quasar/docs/xclipse-regmaps-20261002/summary.json)
(`reg-offsets-base-m1-m2.tsv`, `reg-fields-base-m1-m2.tsv`).

| Medida (SOURCE) | Valor |
| --- | --- |
| Registradores de contexto em comum M1/M2 | 671, **todos no mesmo offset** |
| Campos de contexto com máscara diferente M1 × M2 | **2** (`PA_RATE_CNTL.PRIM_RATE` existe só no M2) |
| SH e UCONFIG M1 × M2 | nenhum offset movido; diferenças de campo só em clock gating (`CGTT_*`), debug de CP/DB e segurança RSMU, todos programados pelo kernel |
| Registradores Samsung-only de contexto (M1 = M2) | 101 (ex.: bloco CVC, `PA_SC_BINNER_CVC_*`) |
| Base × M2: contexto em offset diferente | 338 de 570 |
| Base × Mesa GFX10.3: contexto no mesmo offset | 604 de 619 |

Leitura:
- **530 ≡ 940 no layout de registradores visível ao userspace** (SOURCE). O próprio Quasar já
  usa a tabela TITAN do JimVulkan (feita para o 530) no 940 (`ac_magellan_regmap.h`).
- **O base corresponde ao 920** (INFERRED): segue o GFX10.3 e o JimVulkan roda o 920 com o
  layout GFX10.3 upstream, sem remap.
- O 920 **não** herda o remap MGFX, nem os achados de layout do 940 que dependem dele
  (`CB_COLOR_ATTRIB` Samsung, `CB_RMI_GL2_CACHE_CONTROL` vendor, bloco CB de 9 dwords).

## 4. Mapa de comandos (PM4/CP)

| Item | 920 | 530 | 940 |
| --- | --- | --- | --- |
| Preâmbulo/init de contexto | CLEAR_STATE upstream, sem init (SOURCE) | init a cada submit, sem CLEAR_STATE ("instável no 530") (SOURCE) | tabela de 633 entradas capturada do stock (MEASURED) |
| Bloco CVC + `TILE_STEERING_OVERRIDE` | ausentes no mapa base (SOURCE) | captura PAL zera `0x028374..0x028380`; não toca `0x028384..0x02838C` nem `0x02835C` (SOURCE) | os 8 zerados como no stock; sem isso o triângulo varia (MEASURED, P6.9c) |
| Cache GL2 CB/DB | STREAM/NOA (SOURCE) | STREAM/NOA, 1 slice de L2 (SOURCE) | STREAM/NOA, layout vendor (MEASURED) |
| User fence GFX | desligado no JimVulkan (SOURCE) | idem | ligado no Quasar (MEASURED) |
| Flags de IB | — | — | SBWC flush disponível (SOURCE) |

## 5. Mapa de memória

| Item | 920 | 530 | 940 |
| --- | --- | --- | --- |
| Topologia | reporta VRAM dedicada sem ter; JimVulkan rebaixa VRAM→GTT (SOURCE) | UMA (INFERRED) | só GTT; heap DEVICE_LOCAL forçado (0014) (MEASURED) |
| MTYPE de VA | knob, default 0 no JimVulkan (SOURCE) | idem | knob presente (SOURCE) |
| Janela de 32 bits | UNKNOWN | UNKNOWN | imports com `RADEON_FLAG_32BIT` (0018) (MEASURED) |
| dma-buf estrangeiro | UNKNOWN | UNKNOWN | recusado antes do winsys (0017) (MEASURED) |
| GMR swap | INFERRED igual | igual (SOURCE) | presente (SOURCE) |

## 6. Mapa de shaders

| Item | 920 | 530 | 940 |
| --- | --- | --- | --- |
| ISA ACO | GFX11 (SOURCE) | GFX11 (SOURCE) | GFX11 (MEASURED) |
| Correções ACO do JimVulkan | Minecraft (`d58ca5e`) | idem | não portadas; checar se se aplicam |
| Export de cor 16-bit | encodings medidos no 920 (SOURCE) | UNKNOWN | só o primeiro VGPR é lido; 32_ABGR (0012) (MEASURED) |
| Compute | — | — | ABI 9/3/0, P6 35/2/0; quatro casos imagem/texel só com wave64 (P7.2) (MEASURED) |
| Formatos comprimidos | ASTC/ETC2 nativos, BC por emulação (SOURCE) | idem (SOURCE) | BC1–BC3 amostráveis, BC4–7 sem suporte nativo; ASTC emulado (MEASURED/SOURCE) |

## 7. Diferenças 530 / 920 / 940 que mudam código

1. **Mapa de registradores:** 530 = 940 (remap MGFX); 920 = GFX10.3. É a maior divisão.
2. **Escala (530 / 920 / 940):** 2 / 6 / 12 CU e 1 / 3 / 4 RB. Tudo que codifica topologia (raster config,
   binning, CVC, steering, `PA_SC_TILE_STEERING_OVERRIDE`, limites de waves) é por modelo.
3. **Init de contexto:** três políticas diferentes hoje (§4).
4. **Memória:** 920 reporta VRAM; 940 só GTT; 530 desconhecido.
5. **Telemetria de kernel:** o 530 não conta timeout/fault em `gpu_info`.

## 8. Reutilizável diretamente

| Componente | Por quê | Rótulo |
| --- | --- | --- |
| Winsys, submissão, syncobj, VA, BO, imports (0017/0018) | mesma UAPI e o mesmo driver de kernel (530); mesma família de fork (920) | SOURCE (530) / INFERRED (920) |
| diag3 inteiro (contadores, forense, pós-falha, amostrador, coletor) | mesma UAPI; trocar só a interpretação de `gpu_info` no 530 | SOURCE |
| 0019 (descriptor pool) | código RADV genérico | SOURCE |
| 0011 (preâmbulo) | já resolvido de outra forma no JimVulkan (buffer 2048 quando há init) | SOURCE |
| Achados de layout MGFX no 530: `CB_COLOR_ATTRIB` Samsung, `CB_RMI_GL2_CACHE_CONTROL` vendor, runs de DB (0013), CB de 9 dwords | máscaras M1 = M2 | SOURCE |
| Método de captura do stock (`libquasar_ib_capture.so`, `decode-pm4.py`) e vk-scenes com o stock como oráculo | independente de modelo | MEASURED no 940 |

## 9. Precisa de port ou de medida própria

| Componente | Motivo |
| --- | --- |
| Valores do init de contexto | captura do stock em cada modelo; não reaproveitar a tabela do 940 no 530 nem vice-versa |
| Bloco CVC no 530 | captura do JimVulkan não cobre 4 dos 8 registradores |
| Export 16-bit (0012), filtragem/MSAA retirados em 0013, BC (0015) | capacidade de hardware medida só no 940 |
| Heap/topologia (0014) | 920 reporta VRAM |
| Tudo de layout no 920 | mapa base GFX10.3, sem remap MGFX |
| Guard de materialização e user fence | avail elimina bloqueio CPU no 940, mas Cuphead ainda TDR; diag4 UF0/UF1 nativamente PASS; Cuphead UF0 FAIL, UF1/GTA NOT TESTED; não transferir resultado para outros chips |

## 10. Desconhecido

- Kernel do 920 (não local), `lockup_timeout` efetivo de qualquer aparelho, VA32 e dma-buf no 530/920.
- Se o 530 também precisa do CVC completo e de `TILE_STEERING_OVERRIDE`.
- Comportamento real de export de cor, ASTC/ETC2 nativo e DCC no 940 e no 530.
- Identidade do driver Samsung do 530 frente ao 920/940 (binário diferente; não analisado por dentro).

## 11. Primeiros testes de baixo risco (ordem sugerida, quando houver aparelho)

Todos em uid 2000, com o driver Samsung como oráculo e sem tocar o caminho do 940:

1. **Identidade** (`radv-icd-probe`/`sgpu-profile-probe`): chip_rev, família, `gpu_info`,
   heaps, e `summary`/`mem_info` do kernel.
2. **Captura do stock** com `libquasar_ib_capture.so` no triângulo e em vk-scenes: tabela de init
   de contexto, valores CVC/steering, raster config. Comparar com a captura do JimVulkan (530) e
   com o mapa base (920).
3. **Triângulo determinístico** com o ICD do JimVulkan e depois com o ICD Quasar acrescido só do
   modelo novo, 10/10 por variação.
4. **vk-scenes 57 cenas** contra o stock, como no Nível 1 do 940.
5. **Compute ABI/P6** e **diag3 regressão/controles** (`run-diag3-*-device.sh`) para validar a
   telemetria naquele kernel.
6. Só então: ctx init completo (CVC) no 530 como A/B de uma variável.
