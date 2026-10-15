# Quasar v0.3.4 — menor custo de CPU

[Quasar-v0.3.4-cpu.zip](Quasar-v0.3.4-cpu.zip) copiado para Download do SM-S926B em 15/10 às 08:30, com SHA-256 local e remoto conferidos: `636b5539bfe2ad823309a7abe12d92301ada951f1b8a89d14a53e08770544277`. [Registro](device-delivery-public.json). O agente não importou nem selecionou o pacote no app.

A tradução de registradores usa tabelas diretas em vez de busca binária. Foram conferidas 332.800 combinações contra a v0.3.3. A função isolada ficou cerca de 9,6 vezes mais rápida no teste de CPU; esse número não representa ganho de FPS. As regras de sincronização, shaders, BCn e a correção de swapchain da v0.3.3 foram preservados.

O binário passou em oito famílias de renderização com pixels e sentinelas conferidos, cinco execuções da candidata e duas resoluções de apresentação BufferQueue GPU-only. Oito frames por resolução, zero pixels incorretos e contadores de falha estáveis. O resultado de 23% mais lento mostrado na tela pertence à v0.3.3.

**Observação posterior:** o usuário executou a v0.3.4 e a tela mostrou 51 de 51 verificações aprovadas. O benchmark foi inválido: faltou uma rodada de OIT e uma cena apresentou variação superior a 15%. O log confirma que o launcher enviou SIGKILL ao processo da primeira rodada antes da conclusão. A decisão interna que provoca isso ainda não foi localizada. O usuário manteve a orientação de não alterar o app, e a falha permanece pendente. [Sequência e limites](../../../data/devices/SM-S926B/2026-10-15-faux-first-round/README.md). Jogos, scanout físico e CTS continuam sem validação. O perfil e o arquivo de fontes preservam o estado anterior ao teste do usuário.

- [Implementação, investigação e limites](../../../quasar/radv-integration/magellan-quasar4-cpu-map/README.md).
- [Resultados e comparação com a implementação anterior](../../../data/devices/SM-S926B/2026-10-15-cpu-map/README.md).
- [Hashes e verificações do pacote](package-validation.json).
- [Fonte alterada, série e evidências](Quasar-v0.3.4-cpu-source-evidence.zip).

Biblioteca SHA-256: `d470db3e437a5eb56691e8529b2b2b7fb7bc52eee58d15e05a662d6842d80710`. Base Mesa e migração BCn permanecem como na v0.3.3.
