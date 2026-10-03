# Por que o diag6 deixou os jogos rodarem, e como transformar isso em correção

> Histórico arquivado em 2026-10-03; [estado vigente](../../../docs/current-status.md).

Rodada2026-10-02, SM-S926B / Xclipse940 / Android16 / Mesa26.3.0-devel.

## Resultado concreto

Produção0022 perdeu o device no Cuphead: fence GFX presa, GTO214→215, GPF0.
O diag6 passou do mesmo ponto pelo relato do usuário. Cuphead e GTA SA rodaram
no Ludashi; GTA SA também no GameNative. Capturas preservadas mostram comandos
completando, sem novo timeout. Não é ainda garantia de estabilidade prolongada
ou de equivalência de FPS. O ZIP testado foi mantido intacto.

## O que foi mudado de verdade

Além do recorder de memória/sync, diag6 ativa o caminho HANG/NO_UMR do próprio
RADV, já existente na base fixada. Esse caminho:

1. Limita cada batch a um command buffer, evitando encadear command buffers
   diferentes no mesmo submit. Não elimina chaining interno de um CB grande.
2. Protege submits de queues do mesmo device com trace_mtx.
3. Espera a conclusão do submit antes de prosseguir, usando ctx_wait_idle com
   a espera existente de1s. **Não aumentamos timeout ou escondemos DEVICE_LOST.**
4. Escreve breadcrumbs/estado de pipeline na GPU e guarda informações de shaders
   para relatório. Isso também muda o command stream, uso de memória e timing.

Essa combinação contornou o hang na rodada observada. Ainda não sabemos se o
efeito necessário é batch, espera, mutex, trace, ou combinação deles. É indício
útil de ordem/concorrência/lifetime, não prova de uma corrida específica.
Memória alta ou swap de RAM não provam OOM da GPU; não afirmamos que o problema
de memória foi corrigido. Também não atribuímos culpa a outro processo apenas
por observar registradores globais ou uma fence externa pendente.

## Como fechar o fix sem depender do diagnóstico completo

O controle diag7-split mantém produção22 + recorderdiag3/observerdiag5 e muda
somente o batch no pci73a0. Não ativa HANG, espera CPU, trace mutex ou GPU
breadcrumbs. SINGLE_CS=0/1 permitirá comparar os dois caminhos no mesmo binário.
Replay de patches PASS; **ainda não compilado nem validado na GPU/jogos**.
Não foi enviado ao usuário e não substitui o diag6.

Antes da próxima entrega: compilar, executar vários CBs por submit, conferir
waits/signals/dependência finita, regressão220/AHB/memória e counters; depois
comparar o mesmo jogo, launcher, configs e ponto de gameplay. Só promover uma
mudança que sobreviva a esse teste e preserve a execução assíncrona correta.
Se batch1 não bastar, isolar os demais efeitos, um por vez.

Esperar idle globalmente não pode virar fix automático: Vulkan permite enfileirar
trabalho que espera um semáforo que o host sinalizará depois. Se o primeiro
submit bloquear a CPU, essa sinalização futura pode nunca ser enviada e uma
dependência válida parecerá um hang. Precisamos corrigir o mecanismo necessário,
não depender permanentemente da serialização de debug.

## Bug visual separado

Usuário relata corrupção no Ludashi e não no GTA/GameNative. Os dois usam
Wrapper. Logs: Ludashi RESOURCE_TYPE=auto/cacheBCn1; GameNative opaque/0.
Proton/DXVK também diferem. Isso não prova que um desses campos é a causa, nem
isenta o driver: o stock funcionava com as configurações do Ludashi.

Controle visual proposto: mesmo diag6/jogo/container Ludashi, mudar apenas
RESOURCE_TYPE para opaque. Se não resolver, restaurar e testar só cacheBCn0.
Não fizemos essas mudanças automaticamente, nem presumimos que "fiz tudo"
confirma esse A/B específico. Cuphead/GameNative e efeito em FPS não medidos.

Os fixes0020/0021/0022 corrigem VOPD, delayALU e formatos de vertex prolog/GPL
com provas nativas, mas isoladamente não resolveram o hang do Cuphead.

[Resultados e limites](../../../data/devices/SM-S926B/2026-10-02-gpu-report-12/RESULTS.md) ·
[Controle split-only](../../../quasar/radv-integration/mesa-26.3-devel/submit-batching-20261002/README.md).
