# P6.7 — variabilidade do rasterizador: investigada a fundo, causa não isolada (2026-09-23)

> **Causa encontrada em P6.9c (2026-09-27, SM-S721B):** o bloco exclusivo
> Samsung `CVC_*` (binning com buffer de visibilidade e `ALLOW_SKIP_BIN`,
> dwords de contexto `0xdd..0xe3`) nunca era escrito pelo Quasar; como
> `CLEAR_STATE` é no-op no MGFX, ele herdava o estado do cliente anterior da
> GPU. Zerado no ctx init: 143/143 triângulos corretos contra 50/67 sem o fix.
> O "corte perto do ápice" abaixo era bin pulado, e `fs=312` é cobertura
> completa com cor constante (não `1152`). Ver
> [`p69c-register-layout-20260927/`](../p69c-register-layout-20260927/README.md).

> Correção P6.8: a igualdade dos 672 dwords prova apenas que aqueles bytes
> do IB de draw não explicam o par 206/186. P6.8 capturou também o IB de
> preâmbulo indireto, chunks CS e BOs pré-submit; ainda não provou igualdade
> de estado/metadata internos. As afirmações antigas abaixo de que não pode
> existir correção por comando e de que a causa está definitivamente dentro
> do rasterizador eram inferências excessivas. Ver
> [`RESULTS.md`](../../../../data/devices/SM-S926B/2026-09-23-p68-raster-01/RESULTS.md).

## Resultado deste marco

**Não é PASS.** `fs_invocations` continua variando (186/206/112/0) entre
execuções do mesmo binário. Três hipóteses diretamente testáveis foram
descartadas com evidência direta (uma delas revelou um risco real de hang).
A causa raiz não foi isolada nesta sessão. Classificação honesta, seguindo o
mesmo padrão do P6.4: **ANALYZED, não PROVEN**.

`0006-p67-binning-sync-diagnostics.patch` aplica sobre os cinco patches
anteriores (`0001` a `0005`, nessa ordem). Um único arquivo,
`src/amd/vulkan/radv_cmd_buffer.c`: três knobs de diagnóstico, todos
gateados por variável de ambiente, **todos desligados por padrão** — nenhum
promovido a comportamento default, porque nenhum teve o efeito esperado (ou
teve um efeito perigoso).

## O achado mais importante: o command buffer é byte a byte idêntico

Capturado (LD_PRELOAD interposer) o IB real de duas execuções consecutivas
do mesmo comando exato — uma que produziu `fs_invocations=206`, outra
`186`. `diff` entre as duas capturas: a única linha diferente é o
comentário de metadata do próprio interposer (endereço de mmap do processo
capturador, que naturalmente muda). **Os 672 dwords de dados do command
stream são idênticos, byte a byte.**

Isso fecha apenas a pergunta "há bytes diferentes nestes 672 dwords?"
com um **não**. Não exclui preâmbulo indireto, metadata, estado implícito
ou outra sequência válida que corrija o problema. Evidência bruta:
[`quasar-run-fs206.txt`](../../../../data/devices/SM-S926B/2026-09-22-p62-graphics-capture-01/raw/p67/quasar-run-fs206.txt),
[`quasar-run-fs186.txt`](../../../../data/devices/SM-S926B/2026-09-22-p62-graphics-capture-01/raw/p67/quasar-run-fs186.txt),
[`quasar-fs206-vs-fs186-diff.txt`](../../../../data/devices/SM-S926B/2026-09-22-p62-graphics-capture-01/raw/p67/quasar-fs206-vs-fs186-diff.txt).

## Padrão espacial: corte consistente perto do ápice, não ruído aleatório

`QUASAR_ROW_MAP` mostra que a execução "ruim" (186) cobre o triângulo
**linha por linha, com contagem idêntica à execução "boa" (206)**, até a
linha 39. Na linha 40 a contagem cai pela metade, e depois da linha 47 o
resto do triângulo (até o ápice em y=56) simplesmente não recebe nenhum
fragmento naquela execução. Isso não é corrupção espacial aleatória — é um
corte numa fronteira que varia de execução para execução, mas sempre na
mesma região geral (perto do ápice, onde a geometria do triângulo é mais
estreita).

## Três hipóteses testadas

| Hipótese | Teste (knob, off por padrão) | Resultado |
| --- | --- | --- |
| Múltiplos bins competindo (binning) | Decodificado `PA_SC_BINNER_CNTL_0` capturado (`0x19ffed20`) campo a campo | `BIN_SIZE=128×128` para um framebuffer de 64×64 — **a imagem inteira cabe em um único bin**. Uma corrida entre bins não é estruturalmente possível aqui. Linha de investigação fechada, não apenas descartada por falta de efeito. |
| Desabilitar binning resolveria | `RADV_XCLIPSE_NOBINNING=1` força `radv_get_disabled_binning_state()` em vez do bloco de estado capturado do stock | **Travou o processo de teste** (estado `S`, preso em `drm_syncobj_array_wait_timeout`, em toda execução tentada, incluindo processos subsequentes do mesmo loop). Aparelho recuperado totalmente após `kill -9`, confirmado com o binário já conhecido bom logo em seguida. Evidência de que o caminho de binning não é opcional neste chip — **não seguir essa direção**. |
| O flush `FLUSH_AND_INV_CB_META`/`PIXEL_DATA` (emitido após *todo* draw, quando o próprio comentário do código diz que deveria ser só após o "clear draw") está interferindo | `RADV_XCLIPSE_CBFLUSH_SKIP=1` pula esse par de eventos inteiramente | Sem hang, mas **sem efeito** na distribuição 186/206 (10 execuções) |
| Falta uma barreira síncrona real logo após o draw (o stock tem `RELEASE_MEM`+`ACQUIRE_MEM` imediato; o Quasar só tem um `RELEASE_MEM` solto, nunca aguardado, nesse ponto) | `RADV_XCLIPSE_FORCE_FB_FLUSH=1` chama `radv_cs_emit_cache_flush()` com `RADV_CMD_FLUSH_AND_INV_FRAMEBUFFER` logo após o draw, forçando um flush+wait síncrono real | Sem hang, `copy_mismatch=0` preservado (P6.6 intacto), mas **sem efeito** na distribuição 186/206 (10 execuções) |

## Interpretação

O IB de draw igual, o A/B de flush negativo e o bin único restringem as
hipóteses, mas não provam o ponto exato de falha nem impossibilidade de
correção por estado/comando. Rasterizer/firmware interno permanece hipótese
**ANALYZED, NOT PROVEN**; P6.8 ampliou a captura e rejeitou outros A/B sem
estabelecer causa raiz.

## O que continua provado e intacto

`copy_mismatch=0` e `guard_violations=0` em toda execução, independente de
`fs_invocations` (P6.6 intacto). Compute P5.2: 11/11 execuções
numericamente corretas (`wrong=0`); a mesma instabilidade de cleanup
intermitente pós-sucesso já documentada no P6.6 apareceu de novo, sempre
depois do resultado correto já ter sido impresso — confirmado reexecutando
com saída completa (não truncada). Controle stock: `wrong_pixels=0
first_triangle=PASS`, determinístico como sempre.

## Evidência bruta

Em [`data/devices/SM-S926B/2026-09-22-p62-graphics-capture-01/raw/p67/`](../../../../data/devices/SM-S926B/2026-09-22-p62-graphics-capture-01/raw/p67/):
as duas capturas de IB byte-idênticas, o decode completo de ambas, o decode
da IB stock, o diff, e o log de reprodução completo com a distribuição de
10 execuções em três lotes distintos.
