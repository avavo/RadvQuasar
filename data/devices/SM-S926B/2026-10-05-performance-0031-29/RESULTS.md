# Desempenho: BCn e custo de sincronização — 2026-10-05

Pedido: investigar ~20 FPS a partir dos logs existentes e otimizar, mantendo
as correções de estabilidade. Não há teste novo de FPS de jogo nesta rodada.

**Atualização posterior:** usuário testou geom8≈lt2 em visual/FPS e perf1
reproduziu ERR_GFX_STATE. Estes microbenchmarks não mudam para PASS de jogo.
[Captura e limites](../2026-10-05-rdr2-benchmark-geom8-perf1-30/RESULTS.md).

## Logs existentes

No final da captura `rdr2-lt2` (diagnóstico equivalente ao geom7):

- BOs vivos ~4,38 GB, pico ~4,55 GB; populados SGPU ~4,37 GB.
- RSS ~1,42 GB; swap do processo ~2,34 GB; swap livre ~31,5 MB / total ~4 GB.
- 78.194 submits de materialização: ~6,916 s acumulados em ~1.072 s de captura.
  Esperas de materialização: ~0,424 s acumulados. Isso não sustenta que o
  guard seja o principal custo constante de FPS **no lt2**; pode haver picos.
  Não extrapolar para geom7, cujo guard é diferente e espera sinalização.
- A captura não contém timestamps por frame/draw ou perfil CPU/GPU suficiente
  para atribuir os 20 FPS a uma causa única. O geom7 de produção também não
  contém perfil BCn/compilação detalhado com logging normal desligado.

**SUPPORTED:** pressão forte de memória nessa sessão. Não prova OOM, nem que
o jogo atual, após RAM Plus de 16 GB, tenha o mesmo perfil. **LIKELY:** custo
da sincronização excessiva. **OPEN:** divisão CPU/GPU/memória do FPS do RDR2.
Propriedades debug Mesa/RADV não estavam forçadas nesta rodada; a build de
produção não liga o recorder, `RADV_DEBUG=hang` ou ACO sem otimizações.

## 0031 — otimização preservando valores

Especialização do decoder por formato e nível de estatísticas, ambos incluídos
na chave de cache; remove branches/formats não usados e instrumentação de
histograma quando logging está desligado. LUT EAC só é criada se o carrier
EAC realmente for usado: elimina sua alocação/cópia/residência desnecessária
nos planos do 0030. Descritores não usados continuam válidos, com BO existente.

`RADV_XCLIPSE_BC_SPECIALIZE=0` conserva o caminho genérico para controle.
Logging ativado conserva estatísticas. Não desliga barreiras, não muda os
planos exatos do 0030 e não aumenta timeouts.

Sonda: 512×512, 64 uploads por command buffer; pipeline aquecido fora da
medição GPU, timestamps Vulkan. Cinco pares alternados no mesmo aparelho,
mesmo workaround modo 1. Frequência não fixada; variação DVFS não eliminada.

| Formato | Mediana antes, ms/64 uploads | Com 0031 | Mudança |
| --- | --- | --- | --- |
| BC4 | 6,25 | 4,26 | ~32% menos tempo |
| BC5 | 19,17 | 16,65 | ~13% menos tempo |
| BC7 | 74,61 | 76,60 | **Sem ganho demonstrado**, ~3% maior nesta amostra |

Todos os 30 processos: pixels/guards corretos, contadores GPU inalterados.
São medidas de upload/decodificação, **não percentuais de FPS em jogo**.

## A/B de esperas após draw

O 0023 padrão (modo 1) drena VS/PS após cada draw e CS após cada dispatch.
Modo 2 já existente conserva o dreno antes dos flushes CB/DB, mas não após
cada draw. Não é "desligar toda a sincronização"; também não está comprovado
que cubra todos os hangs anteriores.

Sonda com a mesma textura decodificada e 256 tiles/draws, 512×512 total;
cinco pares alternados, somente o modo de espera mudou:

| Modo | Mediana GPU | Verificação |
| --- | --- | --- |
| 1, padrão seguro | 1,486 ms | wrong=0, guards=0 |
| 2, experimental | 0,519 ms | wrong=0, guards=0 |

~65% menos tempo nesse workload; contadores sem mudança em dez execuções.
**PROVEN:** custo na sonda. **OPEN:** ganho e estabilidade no RDR2.
O default de produção permanece modo 1; modo 0 não foi testado/recomendado.

Logs privados: `quasar/build-bcn-0030-20261005-01/bench-repeat2-summary.log`
e `draw-ab-summary.log`; resumos em `raw/`.

## Regressão e candidato separado

Geom8 mantém modo 1; replay 31 patches/109 arquivos PASS. Perf1 muda só uma
linha do default para modo 2, em addon fora da série de produção; replay
31+1 PASS. Sem recorder, sem esperar CPU idle por submit, sem fake capabilities.

- Geom8: **540/540 BCn**, incluindo controles Samsung exatos; logging e modo
  genérico 12/12 cada. Geometria 10/10.
- Perf1: **276/276 BCn emulados**, geometria **10/10**, pixels/guards corretos.
  A build real sem override confirmou `workaround mode=2` no log.
- Ambos: 219/220 arquivos da regressão antiga idênticos; só a prancha de
  formatos BC expandidos difere. Prancha geom8/perf1 **byte-exata entre si**;
  células nativas antigas intactas e opt-out recupera referência histórica.
  Os demais 219 não mudam. Triângulos/imports/AHB/memória passaram.
- Todos os seis contadores SGPU permanecem **zero**, inclusive ao final.

Isso valida os workloads nativos exercitados, **não jogos longos**. Os dois
pacotes são mantidos separados para a comparação necessária no RDR2.

## Entrega

`AMD_RADV_Quasar_v0.2.5_geom8.zip` e `AMD_RADV_Quasar_v0.2.5_perf1.zip`
criados em Downloads do PC e enviados a `/sdcard/Download/`; SHA do ZIP no
telefone igual ao artifact local. Layout verificado: apenas meta+ICD ELF64
AArch64; biblioteca extraída igual à testada. [Manifest](package-manifest.json).
O envio não instala/seleciona driver. Este agente não alterou a configuração
do jogo ou propriedades do sistema nesta rodada.

32 checks host BCn/pacotes novos PASS; 20 checks de navegação/pacotes antigos
PASS; auditoria documental sem link quebrado. Mirror ChatGPT/quasar é junction
da árvore canônica, portanto as alterações estão alinhadas automaticamente.
Builds e validação acima precedem a rodada de documentação/commit/push;
nenhum PASS de benchmark do jogo foi acrescentado durante essa rodada.

## Próxima medição necessária

Mesmo trecho/save, configurações e launcher, comparar geom8 padrão e candidato
modo 2. Capturar FPS/frametimes e contadores GPU; parar em primeiro aumento
de GTO/fault. Não promover a redução de esperas com base só nas sondas.
Não sugerir outra vez o grow-test que reiniciou o aparelho.

## Benchmark anunciado e lt2 vs geom7

O usuário vai executar o benchmark RDR2 duas vezes, uma por driver geom8/perf1.
**PENDING:** ainda sem números finais; não inventar resultado nem confundir
a redução de 65% na sonda com ganho de FPS do jogo.

Observação adicional: **lt2 teve mais FPS que geom7**, segundo o usuário.
A revisão encontrou uma diferença funcional, não apenas diagnóstico:
lt2 tem o guard WAIT_AVAILABLE, geom7 espera conclusão no guard antigo.
[Comparação, evidência e limites](../../../../docs/investigations/rdr2-vulkan/geom7-vs-lt2.md).
O guard de geom8/perf1 não foi modificado durante o benchmark anunciado.

Fechamento documental para publicação: **76 checks host focados PASS**
(BCn, pacotes, parsers, captura e navegação); replay 31/109 PASS; auditoria
sem links quebrados. [Saída host](raw/host-publication-tests.log).
Não equivale à suite histórica inteira nem a outra execução de GPU/jogo.
