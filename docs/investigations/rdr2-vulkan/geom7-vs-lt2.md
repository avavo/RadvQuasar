# Geom7 teve menos FPS que lt2 — comparação pendente

Atualizado em 2026-10-05. O usuário confirmou **lt2 mais rápido que geom7**.
Registrar a observação, sem inventar uma causa ou descartar o relato porque
lt2 é diagnóstico. Não alterar os drivers durante o benchmark geom8/perf1.

**Atualização:** usuário relata geom8≈lt2 em FPS e visual; perf1 reproduziu
ERR_GFX_STATE. O benchmark não trouxe relatório numérico nem perfil contemporâneo
completo. Isso não prova ou refuta sozinho a causalidade do guard.
[Logs e limites](../../../data/devices/SM-S926B/2026-10-05-rdr2-benchmark-geom8-perf1-30/RESULTS.md).

## Diferenças confirmadas no código

| Caminho | Geom7 | rdr2-lt2 |
| --- | --- | --- |
| Base funcional | 0001–0029 | Mesma base + addon diagnóstico |
| Esperas por draw/dispatch | `hang_wa=1` | Log confirma `hang_wa=1` |
| PWS / CP DMA prefetch | PWS ligado / prefetch desligado | Log confirma `pws=1 prefetch=0` |
| Guard winsys de materialização | Binary wait com `WAIT_FOR_SUBMIT`, espera sinalização | Timeline point 0 com `WAIT_FOR_SUBMIT|WAIT_AVAILABLE`, espera existência; fallback conservador |
| Marcadores GPU | Não | `WRITE_DATA` sem write-confirm após draw/dispatch/prefetch/drain |
| Recorder | Não | Thread/censos/ring/observação e captura de falhas |

**PROVEN:** não diferem só em logging. A espera antiga pode serializar o CPU
com a GPU antes de converter/exportar fences. O kernel SGPU disponível
(`drm_syncobj.c`) distingue explicitamente existência de fence e sinalização.
Isso reduz sobreposição CPU/GPU, um mecanismo capaz de reduzir FPS.

O [A/B nativo anterior](../../../data/devices/SM-S926B/2026-10-05-rdr2-sync-ab-21/RESULTS.md)
com trabalho de ~790 ms já provou a diferença: submit vazio com guard antigo
~787–791 ms; guard AVAILABLE ~0,17–0,32 ms, sem eliminar a dependência GPU.
É evidência causal do bloqueio nesse reproducer, **não prova de FPS no RDR2**.
Essa mudança continuou apenas nos addons; não está no geom7, geom8 ou perf1.

Fonte de comparação: [addon lt2](../../../quasar/radv-integration/mesa-26.3-devel/prefetch-20261005/diag-rdr2-lt2.patch),
`ac_drm_syncobj_wait_materialized` da série limpa 0001–0031 e logs salvos.
O custo baixo do guard **no lt2** (0,424 s acumulados) não mede seu custo no
geom7: são implementações diferentes. Não usar esse número para descartá-lo.

**SUPPORTED por configuração atual dos builds:** os diretórios usados têm
`debugoptimized`, O2, `b_ndebug=true`, sem LTO/LLVM, Android API34 e
`-march=armv8.2-a` iguais. Não há diferença identificada de otimização host
que explique os FPS. Configuração atual não substitui manifest por artifact
antigo; esta checagem não prova igualdade de todos os shaders gerados.

## O que os registros permitem comparar

- Geom7: `screen-bench.png` mostra **9,3 FPS num instante** do benchmark externo,
  cena da ponte/vegetação. Não é relatório final de média/mínimo/máximo.
- Lt2: prints/relato de **17–39 no overlay**, gameplay/menu de outra cena.
  Captura de 17,9 min, sem incremento de contadores GPU.
- Não existe benchmark pareado dos dois artifacts, mesmo trecho, caches,
  temperatura, clocks e pressão de memória registrados. Isso não invalida a
  observação do usuário, mas impede atribuir toda a diferença ao guard.
- A ausência de prefetch e o dreno modo 1 são comuns; **não explicam por si
  a diferença entre estes dois**. O perf1 investiga outro custo, modo 1→2.

## Hipóteses e estado

- **SUPPORTED / primeira candidata:** guard antigo de materialização cria
  esperas CPU desnecessárias. Há diferença de código e A/B nativo prévio;
  falta medir o quanto participa do frame do RDR2.
- **OPEN:** marcadores mudam a sequência/timing de comandos e alocações.
  Não é justificativa para ativar o recorder inteiro como "otimização".
- **OPEN:** diferença de cenas, caches, DVFS e memória/swap das sessões.
- **REFUTED:** assumir que lt2 é necessariamente mais lento por ter logs,
  ou que compartilha exatamente o comportamento de espera do geom7.

## Próximo isolamento após o benchmark atual

Sem misturar com geom8/perf1: comparar o mesmo baseline com **somente** o
guard AVAILABLE, preservando timeout, fallback e recusa de export sem fence.
Capturar tempo de submit/export/present, GPU/frame e contadores. Não retirar
o guard: export de fence inexistente pode bloquear o kernel SGPU.
Só implementar/promover após validação; nenhum novo patch ou ZIP foi criado
nesta documentação. Não executar sondas com o jogo aberto.
