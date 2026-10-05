# 0027 — barreiras PWS no 940 (hang do RDR2), SM-S926B, 2026-10-05

Continuação de [0026](../2026-10-05-scratch-0026-23/RESULTS.md).
Patch: [0027](../../../../quasar/radv-integration/mesa-26.3-devel/pws-barrier-20261005/README.md).
ICDs: geom4 (`584498364e9bd491…`, geom2 + 0026) e geom5 (`877f44212c1b932b…`, geom4 + 0027).

## RDR2 com o geom4: o primeiro hang continua

O usuário repetiu o trecho (entrada no gameplay depois das cutscenes) com o geom4 e viu
o `ERR_GFX_STATE` de novo.

- `/proc/<pid>/maps` do RDR2.exe (via `run-as`) mostra `Quasar 940 v0.2.5-geom4/vulkan.quasar.so`;
  sha256 do arquivo no aparelho `584498364e9bd491…`, o mesmo do pacote.
- Contadores: GHG 31→32, GTO 27→28, GPF 4→4. Um timeout, sem page fault novo.
- Driver carregado às 14:12:12. Às 14:16:41 uma thread do jogo consulta
  `vendor.mesa.vk.abort.on.device.loss`, lida só por `vk_device_set_lost`. O dispositivo foi
  perdido 269 s depois da carga; no diag3 o primeiro timeout veio 234 s depois do READY.
  Mesmo ponto do jogo.
- Logcat integral privado em `quasar/build-rdr2-geom4-20261005-01/`.

O 0026 corrige o scratch, mas não é a causa desse hang.

## O estado da GPU no hang é o mesmo do GTA SA

O diag3 leu os registradores no STALL, 2265 ms depois do submit e antes do reset do kernel
([diag3](../2026-10-05-rdr2-diag3-capture-22/RESULTS.md), log privado). Comparação com o
hang do GTA SA analisado no 0023 ([diag8](../../../../quasar/docs/gpu-hang-hipotesis-20261003.md)):

| Registrador | GTA SA (diag8) | RDR2 (diag3, CS 12707) |
| --- | --- | --- |
| GRBM_STATUS | 0xa800302c | 0xa800302c |
| GRBM_STATUS2 | 0x50000000 | 0x50000000 |
| GRBM_STATUS_SE0 | 0x00000006 | 0x00000006 |
| CP_STAT | 0x80038600 | 0x80038600 |
| CP_STALLED_STAT2 | 0x00010000 | 0x00010000 |
| CP_CPF_STATUS | 0x94000063 | 0x94000063 |
| CP_CPF_BUSY_STAT / STALLED_STAT1 | 0x6 / 0x1 | 0x6 / 0x1 |
| CP_CPC_* | 0 | 0 |

GE/PA/SC/SPI/DB/CB/TA ociosos, só o CP do gráfico ocupado, `MEQ_TO_ME_NOT_RDY_TO_RCV`, dentro
de um IB1. Nenhum shader rodando: o ME está parado num pacote que espera memória. No GTA o
diag8 mostrou qual: o `WAIT_REG_MEM` do fence de um flush CB/DB, cujo valor nunca aparece em
memória. O dreno do 0023 (VS/PS/CS partial flush após cada draw/dispatch) está no IB travado
do RDR2 e não impediu o hang.

O CS travado tem 43 desses pares. 38 deles são `RELEASE_MEM 0070f514 23000000`
(`CACHE_FLUSH_AND_INV_TS` com write-back/invalidação de GL2/GLM/GLV/GL1 no próprio pacote,
fence escrito em memória após write-confirm), quase todos logo depois de cópias CP DMA
(`DMA_DATA`) ([pacotes](raw/barrier-packets.txt)).

## O driver da Samsung não usa essa sequência

Em todas as capturas stock disponíveis (P6.7 de 2026-09-22, init do compile-only do RDR2, e a
sonda abaixo) as barreiras usam o handshake PWS do GFX11: `RELEASE_MEM` com `PWS_ENABLE` e
sem escrita de dado (`80000514 00010000 0 0 0 0 0`), depois `ACQUIRE_MEM` com `PWS_ENA`
esperando no ME/PFP. Não há nenhum `WAIT_REG_MEM`.

## Correção (0027)

No 940, todo flush CB/DB passa a esperar como o stock: `RELEASE_MEM` PWS sem escrita (dwords
idênticos ao stock), `ACQUIRE_MEM` PWS no ME (`00002800 … 80000000 00000000`), e as operações
de cache seguem no `ACQUIRE_MEM` GFX10 que o RADV já usa nas demais barreiras. Sem fence em
memória e sem `WAIT_REG_MEM`. `RADV_XCLIPSE_PWS=0` volta à sequência antiga no mesmo binário.

## Sonda `copy_barrier` ([raw/ab1](raw/ab1))

`vk-geom-probe copy_barrier`: por submit, 64 vezes {cópia de 48 B e de 160 B (CP DMA),
barreira global `MEMORY_WRITE`, render pass cor + profundidade que lê os vértices copiados,
barreira}. Fence com timeout de 6 s por submit; a cor de saída é a profundidade do último
triângulo copiado, então dado velho também falha.

| Driver | Tempo | Submits | Iterações | Erros | Hang | Contadores |
| --- | --- | --- | --- | --- | --- | --- |
| stock | 20 s | 1.634 | 104.576 | 0 | não | iguais |
| geom5 (0027) | 60 s | 5.975 | 382.400 | 0 | não | iguais |
| geom5 + `RADV_XCLIPSE_PWS=0` | 60 s | 5.400 | 345.600 | 0 | não | iguais |
| geom4 | 60 s | 5.389 | 344.896 | 0 | não | iguais |

A captura de um submit confirma os pacotes ([raw/barrier-packets.txt](raw/barrier-packets.txt)).
**O padrão sozinho não reproduz o hang fora do jogo**: a sequência antiga também passou. A prova
antes/depois depende do RDR2. Com o 0027 a sonda fica ~10% mais rápida que a sequência antiga.

## Regressões do geom5

- Geometria 10/10 ([raw/geometry](raw/geometry)). A primeira execução de `draw_auto` falhou ao
  abrir `xfb.vert.spv`, que faltou copiar para o diretório; com o arquivo, PASS
  (`draw_auto2-geom5.log`).
- P7.2 9/9, igual ao stock ([raw/p0027](raw/p0027)).
- Nível 1: 220/220 iguais à referência ([raw/regression-compare.txt](raw/regression-compare.txt)).
- GHG/GPF/GTO sem mudança em todas as etapas (32/4/28).

## Pacote

`AMD_RADV_Quasar_v0.2.5_geom5.zip` (só `meta.json` + `vulkan.quasar.so`), sha256
`c509809849a6526e42caad6800f506b2c56bb9309e3ef71841c09114e5ed7c17`, enviado ao Download do
aparelho e conferido por hash. [Guia](../../../../packages/quasar940-adrenotools/geom5/README.md).

## Limites

Causa do hang do RDR2: **SUPPORTED** (mesma assinatura do GTA, sequência que o stock não usa),
não provada. Se o geom5 ainda travar no mesmo trecho, o evento TS em si não completa (o PWS
também esperaria para sempre); o próximo passo é o recorder com dump do STALL sobre o geom5.
O 0023 continua ativo; removê-lo para ganhar desempenho é um teste separado, depois do jogo.

## RDR2 com o geom5: ainda trava (2026-10-05, 15:01–15:06)

Maps do RDR2.exe (PID 28790) mostram `Quasar 940 v0.2.5-geom5/vulkan.quasar.so`, sha256
`877f44212c1b932b…` no aparelho. Driver carregado às 15:01:24; `vk_device_set_lost` às
15:06:37, 313 s depois (geom4: 269 s; diag3: 234 s). GTO 28→29, GHG 32→33, GPF sem mudança.
O usuário viu o `ERR_GFX_STATE`. **O 0027 não resolve o hang.** O ME não está preso só na
espera do fence: ou o evento TS não completa (o PWS também esperaria), ou a espera é outra.

Próximo passo: o diagnóstico `rdr2-pws1` (geom5 + recorder +
[marcadores do ME](../../../../quasar/radv-integration/mesa-26.3-devel/pws-barrier-20261005/diag-rdr2-pws1.patch)).
Antes de cada flush/draw/dispatch/CP DMA/query/evento e depois de cada flush, o RADV escreve um
marcador (`WRITE_DATA` do ME, sem write-confirm) num slot do command buffer. No STALL, com a GPU
ainda parada, o recorder percorre toda a cadeia de IBs do CS (seguindo os `INDIRECT_BUFFER`) e lê
os slots: o último marcador escrito diz após qual comando o ME parou (`STALL_POS`), e os pacotes
até o próximo marcador saem decodificados com o valor atual de memória (`STALL_PKT`).

Validação do diagnóstico no aparelho: STALL controlado (dispatch de 800 ms com
`QUASAR_DIAG_STALL_MS=300`) localizado corretamente (compute: todos os marcadores passados e
dispatch rodando; gráfico: antes do primeiro marcador, esperando a dependência), `bad=0`;
`copy_barrier` 20 s sem erro, mesma vazão; geometria 10/10; contadores sem mudança.
`AMD_RADV_Quasar_v0.2.5_rdr2_pws1.zip` (só `meta.json` + `vulkan.quasar.so`, ICD
`7accf9fb732f833b…`), sha256 `96aee2ff34a97660e72aaa7e000cff9a37e6ad7a7163e1c7ae8eb7d2536205ef`,
no Download do aparelho.
