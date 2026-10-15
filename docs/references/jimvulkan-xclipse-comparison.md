# JimVulkan/radv-xclipse × Quasar 940 — comparação técnica (2026-10-02)

**Revisão de fonte em 14/10/2026:** os [11 commits até `e4b202e`](../../reports/audits/jimvulkan-11-commits-20261014/README.md) foram confrontados com a v0.3.1, com inventário de 400 entradas de arquivos e manifests conferidos. Há candidatos em wave64, gralloc GPU-only e memória BC; scratch/prefetch/tesselação/cópias BC já têm equivalentes próprios. Essa revisão não aplicou mudanças ao driver nem validou os candidatos na GPU. O histórico abaixo preserva os resultados anteriores.

**Atualização: Cuphead0022 FAIL; diag6-hang captura GPU, não é fix.**
Não portamos novos encodings/políticas do920/530. Reutilizamos o trace/report
da própria baseMesa26.3 para preservar command stream/estado de pipeline.
Native controls/220readbacks/AHB/memória PASS, GTO215 estável. Diag6 game TESTED:
Cuphead passou do hang anterior e GTA SA rodou no Ludashi pelo relato; capturas
sem FAULT/STALL/GTO novo. GTA GameNative também progrediu; rodada concluída pelo usuário.
HANG altera wait-idle, batch1/chaining, mutex e breadcrumbs: efeito causal OPEN.
Usuário relata visual só no Ludashi, GTA/GameNative sem artefato. Ambos usam
Wrapper; RESOURCE_TYPE auto/cache1 versus opaque/0 e Proton/DXVK distintos.
Não atribuir a causa somente ao Wrapper. Diag7-split host replay PASS, sem build/GPU/ZIP.
Serialização/abort explícitos no diagnóstico; nenhum timeout maior/avail/UF0.
Produção continua22, source/build restaurados e SO idêntico.
[Evidência vigente](../../data/devices/SM-S926B/2026-10-02-gpu-report-12/RESULTS.md).
As atualizações seguintes são snapshots anteriores.

**Vigente: 0022 corrige descriptors de vertex prolog/GPL do próprio port940.**
Não é transplante de encodings/formatos do920/530: reutiliza a distinção
desc_gfx_level/core GFX11 já validada para o940. A/B nativo Samsung/0021/fix
parcial/0022 isola as duas tabelas. 220/220 preservados, GTO214/GPF0 estáveis.
Cuphead0022 TESTED / FAIL: driver conferido, fences GFX presas antes de
DEVICE_LOST, GTO214→215/GPF0. Fix nativo não resolveu o hang; GTA0022 NOT TESTED.
Diag5-prolog separado, sem avail/UF0, só build/replay por falta de ADB.
[Evidência atual](../../data/devices/SM-S926B/2026-10-02-vertex-prolog-11/RESULTS.md).
As atualizações seguintes preservam snapshots anteriores.

**Atualização vigente: 0021 também honra `no_delay_alu`.** JimVulkan
`a541db3` já faz o guard no ACO; histórico remete ao port inicial `2c1bcb4`.
RADV Quasar já define a flag para ISA GFX11 Xclipse, mas os passes
`insert_delay_alu` e `combine_delay_alu` não a verificavam. 0021 corrige
apenas esses dois guards, sem importar outras políticas de 530/920.
Dump do shader 3→0 ocorrências, 14 compute/220 graphics/ABI/P6 preservados.
Não demonstra que a instrução era a causa da corrupção ou timeout do jogo.
Cuphead 0020 e 0021 testados e FAIL: 0021 também perde device, GTO+1/GPF0,
fences GFX presas primeiro; visual não resolvido pelo relato. GTA0021 NOT TESTED. Partial-NSA segue
não portado; avail/UF0 continuam addons experimentais, não produção.
[Evidência 0021](../../data/devices/SM-S926B/2026-10-02-visual-delay-10/RESULTS.md).

O parágrafo seguinte preserva o snapshot **anterior ao 0021**.

**Atualização posterior: 0020 integrado e PROVEN nativamente.** A comparação
encontrou um guard perdido no porte: o scheduler VOPD do JimVulkan respeita
`program->dev.has_vopd`; o Quasar só olhava gfx_level/wave_size, embora RADV
desligasse essa capacidade. O mesmo 0019 passa com só `nosched-vopd`; 0020
honra a capacidade sem variável, corrige sete casos compute e preserva
220/220/ABI/P6/AHB. Gameplay NOT TESTED. Não portamos partial-NSA do 920:
`textureGrad`/offset já passam no 940 antes do fix. `no_delay_alu` continua
divergência de fonte não alterada. [Evidência](../../data/devices/SM-S926B/2026-10-02-vopd-fix-09/RESULTS.md).
O restante deste documento preserva a comparação **anterior ao 0020**.

Objetivo: separar o que o port do JimVulkan assume sobre hardware, kernel, registradores,
submissão, shaders e memória, e o que disso o Quasar já usa, diverge ou pode reaproveitar.
Não é prova de compatibilidade de nenhum modelo.

Rótulos: **MEASURED**, **CAPTURED**, **SOURCE**, **INFERRED**, **UNKNOWN**.

## 1. Proveniência e atribuição

- Repositório: <https://github.com/JimVulkan/radv-xclipse>, autor **JimVulkan**. As mudanças
  Xclipse são MIT (`LICENSE`); os arquivos do Mesa mantêm suas licenças (`THIRD_PARTY_NOTICES.md`).
  O README declara uso intenso de IA e teste em SM-S908B (Xclipse 920) e SM-A556B (Xclipse 530).
- Estudado em **`a541db3`** (2026-09-30, Mesa 26.3.0-devel). A auditoria anterior do Quasar
  (2026-09-19) foi em **`b14b877`** (v1.0.0, Mesa 26.2.1), de onde deriva o patch `0001` do Quasar.
- Nenhum código foi copiado para a série de produção nesta rodada. Addons experimentais fora
  da série: `diag3-avail` porta WAIT_AVAILABLE de `56c6729` com atribuição; `diag4-uf1/uf0`
  acrescentam observação de reset e A/B da política de user fence, limitado ao GFX do 940.
- Clone local para estudo: `%TEMP%/quasar-external-refs/jimvulkan-20261002/radv-xclipse`.

Commits depois de `b14b877` (SOURCE):

| Commit | Data | Conteúdo relevante |
| --- | --- | --- |
| `21d8aad` | 09-20 | rebase para Mesa 26.2.3 |
| `d58ca5e` | 09-21 | texturas corrompidas no Minecraft (ACO + `radv_cmd_buffer.c`) |
| `56c6729` | 09-22 | **530 finalizado**, DCC ligado por padrão, `CB_COLORi_VIEW` ligado, correção do mapa SH (`PGM_RSRC3_GS`), **guards de materialização com `WAIT_AVAILABLE`**, profiler |
| `0b22e72` | 09-24 | rebase para Mesa 26.3.0-devel |
| `4334a71`, `a541db3` | 09-30 | upload BC5 rápido (alias EAC), compressão de RT pequenos, fill-clear experimental, gatilhos do profiler |

## 2. Mapa arquitetural do JimVulkan

```text
ro.soc.model + chip_rev (GRBM_CHIP_REVISION)
   └─ ac_xclipse_model: 920 (gen0 mod0x60) | 530 (gen1 mod0x30) | UNKNOWN
        ├─ gfx_level = GFX10_3 (CP, registradores, PM4)
        ├─ gfx11_shader_core = true para qualquer 0x73A0 → ISA GFX11 no ACO
        ├─ desc_gfx_level = GFX11 (descritores de imagem/buffer)
        ├─ 530: family = CHIP_TITAN + remapeamento de registradores de contexto/SH por bloco
        │        (ac_titan_regmap.h, nível 10 por padrão; ac_titan_kmap.h = mapa M1 do kernel)
        └─ 920: CHIP_VANGOGH, layout GFX10.3 upstream
   winsys amdgpu sobre o sgpu (DRM 3.40): sem user fence em GFX, MTYPE 0, heap único, caches de IB/upload
   runtime: guards contra o hard-lock de export (WAIT_AVAILABLE), CPU-wait de 3 s no import de sync_file
   features: emulação BC na GPU no upload, ASTC/ETC2 nativos, DCC ligado, alias BC5→EAC
```

## 3. Tabela por área

| Área | JimVulkan (`a541db3`) | Quasar 940 (0001–0019) | Reutilizável | Precisa adaptação |
| --- | --- | --- | --- | --- |
| Identidade | 920 e 530 por `ro.soc.model` + chip_rev; 940 = UNKNOWN (SOURCE) | `AC_XCLIPSE_940` por chip_rev `0x02600200` (SOURCE, MEASURED) | lógica de detecção | acrescentar 940; manter checagem cruzada |
| Níveis | `gfx_level` GFX10_3, ISA GFX11, `desc_gfx_level` GFX11 (SOURCE) | igual; família mantida `CHIP_VANGOGH` (SOURCE) | sim | — |
| Mapa de registradores | TITAN: remap por bloco para o 530 (SOURCE) | usa a **mesma** tabela TITAN no nível 10 para o 940 (SOURCE, `ac_magellan_regmap.h`) | sim: M1 e M2 têm offsets idênticos (SOURCE, §4 do mapa de portabilidade) | campos que só existem no M2 (`PA_RATE_CNTL.PRIM_RATE`) |
| Bloco CB por MRT | 9 dwords, `CB_COLORi_VIEW` no slot 1, ligado por padrão (SOURCE) | idem via TITAN; `CB_COLOR_ATTRIB` Samsung (0013) (MEASURED) | sim | conferir a correção do JimVulkan para MRT 2+ "double remap" |
| Init de contexto | captura PAL do A55; 530 = init a cada submit sem CLEAR_STATE; 920 = CLEAR_STATE upstream (SOURCE) | tabela própria do 940 (633 entradas) **com bloco CVC + `TILE_STEERING_OVERRIDE` zerados** (MEASURED, P6.9c) | método (captura do stock) | captura do 530 zera só 4 dos 8 registradores CVC/steering (SOURCE) |
| Cache GL2 CB/DB | STREAM/NOA por padrão, LRU por knob (SOURCE) | idem; `CB_RMI_GL2_CACHE_CONTROL` layout vendor (0016) (MEASURED) | sim | — |
| User fence GFX | **desligado** (vendor também não manda FENCE) (SOURCE) | **ligado** (chunk FENCE em todo CS GFX) (SOURCE, MEASURED: escrito) | — | divergência; candidata a A/B |
| MTYPE de VA | knob, default 0 (SOURCE) | knob presente (SOURCE) | sim | — |
| Heaps | heap único / PAL heaps por knob (SOURCE) | 9 tipos / 2 heaps, GTT DEVICE_LOCAL (0014) (MEASURED) | — | 920 reporta VRAM dedicada sem ter (SOURCE) |
| Caches de IB/upload | **ativos** (IB, upload, descriptor pool, staging de shader), sem checagem de fence (SOURCE) | código morto (SOURCE) | não | risco de lifetime se portado |
| Guard de materialização | `WAIT_AVAILABLE` desde `56c6729` (SOURCE) | `WAIT_FOR_SUBMIT` (espera sinal); present bloqueia ~800 ms no controle (MEASURED) | **sim, candidato a A/B** (`diag3-avail`) | — |
| Import de sync_file | CPU-wait até 3 s e importa mesmo assim (SOURCE) | igual (SOURCE); diag3 mede | — | avaliar |
| `sync_has_sync_file` | wait de tempo zero antes do export (SOURCE) | versão upstream que exporta primeiro, só alcançável sem timeline (SOURCE) | sim (guard) | baixo risco no 940 |
| Emulação BC | ligada no núcleo GFX11 (BC4–BC7 decodificado na GPU no upload) (SOURCE) | `textureCompressionBC` segue `emulate_bc`, desligado por padrão; 940 amostra BC1–BC3 (0015) (MEASURED) | shader de decodificação | política por chip |
| ASTC/ETC2 | nativos (códigos medidos no 920) (SOURCE) | emulados (SOURCE) | — | medir no 940/530 antes |
| DCC | ligado (o vendor comprime RTs no 530) (SOURCE) | regra upstream por imagem (SOURCE) | — | medir |
| Export de cor | encodings medidos no 920 (SOURCE) | 16-bit ABGR → 32_ABGR no 940 (0012) (MEASURED) | — | 530 UNKNOWN |
| Preâmbulo | buffer de 2048 dwords quando há init de contexto (SOURCE) | overflow de 512 corrigido em 0011 (MEASURED) | — | — |
| Descriptor pool | upstream | `OUT_OF_POOL` correto (0019) (MEASURED) | 0019 é genérico | — |
| Memória importada | upstream + flags | política dma-buf estrangeiro (0017), VA32 em imports (0018) (MEASURED) | 0017/0018 são de winsys | VA32 depende dos tipos de memória do modelo |
| Diagnóstico | `RADV_XCLIPSE_LOG`, profiler `MESA_XCLIPSE_PROF` (SOURCE) | diag1/2/3 (MEASURED) | ambos | — |
| Declarado mas não definido | — | `ac_drm_dump_gpu_status()` declarado sem corpo; cache MMR nunca preenchido (SOURCE) | — | limpeza |

## 4. Divergências que importam para o Track A (940)

1. **Guard de materialização** (SOURCE + MEASURED): o JimVulkan corrigiu em 22/09 a espera por
   sinal que faz cada present esperar a GPU. No Quasar isso bloqueia o submit até ~800 ms no
   controle e foi o ponto exato do ETIME do Cuphead. A variante avail foi testada no jogo:
   stalls/TDRs continuam, GTO global chegou a 108. Não é fix suficiente.
2. **User fence em GFX** (SOURCE): o Quasar envia o chunk FENCE; o vendor e o JimVulkan não. É
   hipótese de fonte, sem evidência de causa. A/B diag4-uf1/uf0 já passou em controles nativos
   e foi entregue; **Cuphead UF0 TESTED / FAIL**, sem user fence não é fix suficiente.
   UF1/GTA ainda NOT TESTED. O bind GART do BO de fence é condicional, não implica
   flush ENG17 em todo submit. [Relatório](../../data/devices/SM-S926B/2026-10-02-cuphead-memsync-08/RESULTS.md).
3. **Caches de IB** (SOURCE): ativos no JimVulkan e mortos no Quasar. Um porte ingênuo traria
   reuso sem fence.

## 5. O que não copiar às cegas

- Valores de registrador da captura PAL do 530 para outro modelo (escala de CU/RB/TCC diferente).
- `gfx11_shader_core` para qualquer `0x73A0` sem matriz de compute por modelo (o 940 foi validado
  à parte: ABI 9/3/0, P6 35/2/0).
- Caches de BO sem fence.
- Defaults de feature medidos em outro chip (ASTC/ETC2 nativo, DCC, BC5→EAC).
- Comentários do tipo "depth writes still broken" ou "level 0 wedges the GPU": refletem o estado
  do 530 do autor naquela data, não um fato do 940.
