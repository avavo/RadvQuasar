# RDR2 — primeira falha causal observável / diag1

EXP-RDR2-DIAG1-20261005. S926B / Xclipse 940, sem root, ADB, host Windows.
Horários do aparelho em America/Sao_Paulo (UTC−03), 2026-10-05.
Mesa `26.3.0-devel` / `e1f3f372c4a661cd0e71a0cdafc4d469d56ecf35`.
O jogo usa Vulkan segundo o usuário. Não houve troca de configuração pela coleta.

**Resultado do jogo: FAIL / ERR_GFX_STATE. Causa física do hang: OPEN.**
Isso não invalida os resultados nativos de geometria do 0025 nem os amplia.

## Pacote e controles

[rdr2-diag1](../../../../packages/quasar940-adrenotools/rdr2-diag1/README.md):
geom2 / 0001–0025 + recorder diag3 existente + marcador baseline=0025.
Não adiciona HANG/serialização/breadcrumbs do diag6 nem companion BCn geom3.
`READY version=diag3 baseline=0025`; maps do PID 8165 confirmam o pacote.

- [Replay](replay-rdr2-diag1.json): 25 + 2 patches / 117 arquivos, PASS.
- [Geometria](geometry-smoke.log): 10/10 PASS, wrong=0, counters GPU iguais;
  [outputs controlados](raw-geometry/exits.txt). Executados antes do jogo.
- [Host inicial](host-tests-initial.log): 73 testes focados PASS, não teste GPU.
- SO diag1: `caf032411c4f8c583ee4f0f46dfc0c0ac2c1985a9025685d23a49442b294f342`.

## Captura e separação de tentativas

A captura de 2026-10-04 confirmou o erro local geom2, mas não a primeira
falha Vulkan. Baseline GPU imediatamente anterior àquela sessão ausente.
Preservada em `quasar/build-rdr2-capture-20261004-01/` (privada).

A coleta contínua de 2026-10-05 começou às 11:29:32 com GHG=2, GPF=1,
GTO=1 e demais contadores zero. PID 16432 e depois PID 8165 são execuções
distintas; não somar suas durações como uma sessão estável. O usuário
reportou outro erro como "vpi", sem mensagem exata confirmada; esse relato
continua separado do ERR_GFX_STATE. O logcat registra suspensão do PID
16432 pelo launcher às 11:34:30 e morte posterior; não prova crash GPU.
O arquivo TMPDIR dele não sobreviveu à reabertura. Snapshot parcial inicial
e logcat contínuo foram preservados; a tentativa de ler o arquivo ausente
não é uma captura completa.

Às ~11:40 o PID 8165 apresentou ERR_GFX_STATE, confirmado por screenshot
privado e pelo usuário. [Resumo por PID](progress-8165.json) registra
`FAILURE_OBSERVED`, `stability_pass=0`, `hang_fix_proven=0`.

## Sequência comprovada no recorder

[Trecho sanitizado](fault-excerpt-sanitized.log), derivado do raw preservado:

1. CS 9036 completou; CS 9037 permaneceu pendente, user_fence=9036.
2. STALL aos 2853 ms. As duas dependências de API capturadas, handles 5 e
   2759, estavam sinalizadas. O fence capturado da dependência de fila 1042
   estava pendente; posteriormente sinalizou após recuperação. Não dizer
   que nunca sinaliza nem atribuir sua origem a outro processo sem prova.
3. Primeiro erro registrado: `sync.materialize`, result=-62/ETIME, guard
   de 5 s excedido (~5171 ms). Última proveniência do handle 1042:
   `cs.signal.queue value=9037`.
4. GTO=1→2 e, posteriormente, GHG=2→3. GPF permaneceu 1;
   query específica de page fault retornou zero faults.
5. `radv.submit` com zero command buffers retornou -4;
   `vk.queue.lost` registra `VK_ERROR_DEVICE_LOST`.
6. Contexto reset: flags=0→1. WAIT_CS passou de busy para error,
   não done; user_fence permaneceu 9036. O CS não completou durante
   o watcher de 20 s. Sinalização após reset não significa sucesso do job.

Esse é um hang/reset real observado nesta janela, não apenas um erro
genérico inferido do nome GFX. O snapshot do registrador/IB aponta o
primeiro CS pendente, mas não contém seu shader/draw causal.

Memória naquele snapshot: 4288 BOs kernel, 3.753.545.728 bytes, todos
populados; ~1,48 GB MemAvailable e ~71 MB SwapFree. Há pressão de memória,
mas nenhum ENOMEM/novo page fault capturado. Não chamar isso de OOM
comprovado, leak, reclaim causal ou erro de textura.
Handles posteriormente resetados/destruídos não provam lifetime inválido:
os fences de dependência foram capturados separadamente no submit.

## Defeito independente e próximo A/B

O guard `ac_drm_syncobj_wait_materialized` usa WAIT_FOR_SUBMIT sozinho,
que espera **conclusão**, não apenas **existência** do fence. O experimento
histórico diag3-avail já distinguiu essas condições; não resolveu por si só
o hang histórico do Cuphead. Não transferir resultado entre jogos.

[rdr2-diag2](../../../../packages/quasar940-adrenotools/rdr2-diag2/README.md)
altera somente esse guard do winsys para WAIT_AVAILABLE no ponto zero.
Mesmos 5 s, fallback conservador EINVAL/EOPNOTSUPP, sem export de fence
inexistente e sem ocultar falha. Guard do runtime Vulkan inalterado.
Estado: **candidato A/B**, não fix provado do RDR2.

Controles do candidato e tempos estão no
[resultado separado](../2026-10-05-rdr2-sync-ab-21/RESULTS.md).
Se o jogo continuar gerando GTO/reset, o hang permanece mesmo que o
guard deixe de transformar uma espera de conclusão em DEVICE_LOST.
Próximo ramo: conteúdo/dependências do CS e contexto culpado, sem
aumentar timeout, anunciar heaps maiores ou serializar várias coisas.

## Preservação e segurança

[Manifest de integridade](private-capture-manifest.json) identifica raw
privado completo do fault: recorder, logcat all (dump concluído), Wine,
maps, screenshot e snapshots. O excerpt é derivado separado, não raw
redigido silenciosamente. Não publicar logs integrais do launcher ou ENV.
O coletor contínuo UID foi encerrado após salvar o evento; saída interrompida
não equivale a um dump logcat completo. O usuário encerrou o jogo.
Não reiniciamos ADB, Android nem o jogo, nem apagamos caches/saves.
