# 0043 — extensões de memória e descriptors, somente Xclipse 940

Base: perf-restored +0040–0042; BCn/ASTC0030–0032 continuam excluídos.

- `VALVE_buffer_device_address_allocation_alignment`: limite de 64 KiB,
  alinhamento solicitado aplicado à alocação normal e ao VA de imports host.
  Imports FD/AHB já reservam VA com alinhamento de 1 MiB; sparse respeita o
  pedido na reserva virtual. Pedido zero mantém o caminho anterior.
- `VALVE_descriptor_set_host_mapping`: APIs reais de ponteiro/offset/stride.
  Quando a feature é habilitada, ranges dinâmicos residem num prefixo CPU
  mapeado do set, antes dos descriptors GPU; o VA dos descriptors continua
  apontando ao blob original. Inline uniform blocks usam stride de um byte.
  Layouts/compilação dos shaders não são modificados.
- `NV_descriptor_pool_overallocation`: flags SETS/POOLS independentes.
  Objetos extras usam alocação host individual; esgotamento do BO inicial
  pode criar backing por set, sem mover descriptors já referenciados.
  Free/reset/destruição liberam também os backings extras; flags ausentes
  mantêm os limites anteriores. Não há promessa de aceleração dos pools.

Sonda `vk-extension-memory-probe.c`: sete alinhamentos, leitura/escrita por
endereços físicos, import FD, sparse bind+GPU; 144 dispatches de descriptors
por rota, arrays, UBO dinâmico, holes, memcpy/API-copy, host-only, reset/free,
flags independentes e controle de limite sem flags. Valores e guards exatos.
Na primeira revisão, SETS-only esgotou o padding do BO inicial; reserva de
padding foi corrigida antes da segunda execução. Logs da falha preservados.

Provas/limites e diferenças do Wrapper são registrados em
[RESULTS](../../../../data/devices/SM-S926B/2026-10-06-vulkan-extensions-37/RESULTS.md).
Não declarar CTS, jogo ou todos os tipos de descriptor provados por esta sonda.
O Wrapper instalado filtra a extensão VALVE de alinhamento, ainda que o ICD
a implemente; isso não é suporte pelo launcher.

Fontes primárias: [alinhamento](https://docs.vulkan.org/spec/latest/chapters/memory.html),
[host mapping](https://docs.vulkan.org/refpages/latest/refpages/source/VK_VALVE_descriptor_set_host_mapping.html),
[flags de pools](https://docs.vulkan.org/refpages/latest/refpages/source/VkDescriptorPoolCreateFlagBits.html).
