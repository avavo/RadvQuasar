# Quasar v0.3.4 — tradução de registradores na CPU

A tradução de endereços de registradores passou de busca binária em 162 intervalos para três tabelas constantes de acesso direto. O mapa de hardware continua idêntico. O endereço traduzido é armazenado somado a um; zero representa uma entrada sem tradução. Espaços e endereços fora do mapa continuam retornando o endereço original.

O [teste](../../tests/register-map-perf.c) compara a implementação com uma cópia congelada da v0.3.3: 332.800 combinações, incluindo todos os endereços de 16 bits em cinco espaços e entradas de 32 bits. No SM-S926B, a mediana de oito rodadas alternadas de 10.240.000 consultas caiu de 74,99 ms para 7,78 ms: 9,63 vezes mais rápido **apenas nessa função**. Isso não representa multiplicação do FPS ou do desempenho total do driver.

O binário passou em oito famílias de renderização, com imagens lineares e otimizadas de 128×128 a 3840×2160, repetidas em cinco execuções da versão candidata. Todos os pixels e sentinelas foram conferidos. A apresentação BufferQueue GPU-only passou em 1440×3120 e 64×64, oito frames por tamanho, sem bits CPU em imagens protegidas e sem novos contadores de falha. [Evidências derivadas](../../../data/devices/SM-S926B/2026-10-15-cpu-map/public/native-results.json).

As medições de gravação de comandos indicam redução de custo de CPU em vários casos, mas variam com escalonamento e frequência. Quatro execuções diagnósticas fixaram somente o processo do probe no núcleo 9; essa afinidade não faz parte do driver e não foi aplicada ao Faux. Não foi estabelecido um ganho estável de tempo de GPU ou FPS.

## Investigação do resultado do Faux

A tela da v0.3.3 mostrou 23% mais lento na comparação, duas cenas mais rápidas e três mais lentas; 51 verificações contra 48 do sistema. O agente apenas capturou a tela e leu logs existentes. O JSON privado do relatório não estava acessível, portanto a média exibida não foi recalculada. Os logs mostram renderização em 1920×1080 e 3840×2160; a resolução do painel e a data diferem entre as sessões do sistema e do Quasar. [Registro da observação](../../../data/devices/SM-S926B/2026-10-15-cpu-map/public/faux-v033-baseline.json).

Os probes confirmam que imagens lineares podem custar bastante mais que imagens otimizadas. A adaptação de WALK_SIZE/WALK_FENCE usada pelo RadeonSI foi compilada e experimentada, mas não mostrou ganho consistente no Xclipse e foi descartada. Desabilitar flushes e compressão também não resolveu o custo em 4K. Essas mudanças experimentais não estão na v0.3.4. Os registros iniciais de um probe com limpeza duplicada de command buffers foram excluídos; as evidências publicadas usam a versão corrigida.

## Fonte e limites

- Biblioteca: SHA-256 `d470db3e437a5eb56691e8529b2b2b7fb7bc52eee58d15e05a662d6842d80710`.
- [Perfil](profile.json): mesmas 38 alterações Mesa da v0.3.3, 156 entradas de fonte e 65 inputs Quasar. A única entrada de produção modificada é `quasar/include/quasar_register_map.h`.
- Mesa `e1f3f372c4a661cd0e71a0cdafc4d469d56ecf35`, 26.3.0-devel. A migração Mesa/BCn permanece em andamento e fora deste binário.
- ABI do cache `quasar-owned-bc-abi-v4` e ID RADV `4db399c90940ffef1f5b2f51acdbdf97a210d715` preservados: shaders, ISA, registradores emitidos e regras de sincronização não mudaram.
- Build incremental com o runtime v0.3.3 e os demais fontes Mesa congelados. A normalização LF do novo header produziu exatamente o mesmo binário testado. A biblioteca sem strip foi preservada para conferência do empacotamento.
- Não houve interação com a interface do Faux, alteração de clocks ou políticas térmicas. A suíte Faux da v0.3.4, jogos, scanout físico e CTS permanecem sem validação.

Para reproduzir, prepare a árvore Mesa pelo perfil v0.3.3 e use os inputs externos deste perfil com `build-radv-android.ps1 -SourceProfile profile.json`, mantendo o ID RADV acima. Compile o teste de mapa com C11, otimização O2 e `-Iquasar/include`; o probe de renderização usa os mesmos includes e bibliotecas Android do probe de swapchain, além de `fstri.vert.spv` e `perf-solid.frag.spv`.
