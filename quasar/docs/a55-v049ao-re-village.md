# RE Village no A55 — revisão da AN e candidata AO

## Evidência do log 152052

O driver anunciou 2.048 MiB para o heap local da 530, reduzido de 5.541 MiB. Aos 74 segundos, o Machlator informou 3.591 MiB alocados pelo runtime, 2.648 MiB de imagens, 881 MiB de buffers, RSS de 301 MiB, 1.163 MiB em swap e 674 MiB de `MemAvailable`. Os contadores do runtime e do processo medem coisas diferentes. O arquivo termina sem registrar `LOW_MEMORY` ou a causa de encerramento.

O log registra dois fallbacks do tradutor AIR do Machlator. `CS_BuildICB` contém `air.reset_render_command` e `DebugDrawGlobalSparseShadowPS` contém `air.sample_depth_2d_array.f32`. Esses comandos são processados pelo Machlator antes de chegar ao Vulkan. O log não demonstra que eles causam os artefatos observados. O aviso sobre EOR3 também aparece na referência funcional anterior.

## Candidata AO

Na 530, a estimativa de orçamento Vulkan passa a considerar `MemAvailable` com a reserva existente. O orçamento é consultado pelo aplicativo e não obriga a liberação de recursos. A política de alocação física permanece igual. `QUASAR_530_DYNAMIC_BUDGET=0` restaura a estimativa anterior.

A cada 10 segundos de submissões, o driver registra `quasar: 530 memory MiB` em stderr com totais alocados, pico, BOs e imagens vinculadas por classe. Os valores de imagens vinculadas e alocações podem se sobrepor. `QUASAR_530_MEMORY_STATS=0` desativa o resumo. O modo detalhado existente pode ser ativado com `RADV_XCLIPSE_MEM_LOG=1` e escreve no logcat com a tag `QUASAR_MEM`.

O caminho de BCn e a política de heap da AN foram preservados. A AO não implementa os intrínsecos AIR ausentes. A correção deles requer acesso ao tradutor do Machlator. A compilação ARM64 e a integridade do ZIP foram verificadas no PC. A execução no A55 permanece pendente.
