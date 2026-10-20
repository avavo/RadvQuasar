# Revisão de interlock e extensões de memória — 2026-10-20

Esta frente acompanha a investigação dos fechamentos relatados em RE4 Remake,
RE8 e RE9. Não coleta logs de jogos, logcat, bugreports ou tombstones.
Não há reprodução de jogo nem comprovação de estabilidade a partir desta revisão.

## Interlock

`VK_EXT_fragment_shader_interlock` já estava desligada por padrão no commit
`e27333172` da 0.4.6 MM Memory r2. O gate `radv_has_pops()` e o padrão zero de
`RADV_XCLIPSE_POPS` permaneciam iguais no início desta rodada (`9fa22be4b`).
Portanto, o desaparecimento do anúncio não é uma mudança introduzida entre
essas duas revisões.

A justificativa histórica citava o resultado incorreto de um teste com
incrementos sobrepostos. Porém o shader desse teste usa um buffer de endereço
físico sem `coherent`. A especificação exige disponibilidade e visibilidade
das escritas entre invocações; apenas delimitar a seção interlocked não cria
essas operações implicitamente. O resultado histórico, isoladamente, não
separa uma falha do protocolo POPS de uma falha de coerência no teste.
Ver [modelo de memória Vulkan, sincronização de interlock](https://docs.vulkan.org/spec/latest/appendices/memorymodel.html#synchronizes-with).

O teste novo, `vk-interlock-contract-probe`, usa armazenamento `coherent` e
verifica três propriedades: cada pixel recebe todos os incrementos; cada
instância observa o contador correspondente à sua ordem de rasterização; as
guardas antes e depois do buffer permanecem intactas. O controle `noil` remove
o interlock, mantendo os acessos e a coerência. Esse controle contém uma corrida
deliberada e serve apenas para verificar a sensibilidade do teste.

O teste usa uma fence com espera máxima de 15 segundos, em vez de esperar
indefinidamente por `vkQueueWaitIdle`, e uma barreira explícita de escrita do
fragment shader para leitura pelo host. Sua saída registra somente o resultado
do teste sintético. Não executa um jogo.

Há também uma hipótese concreta de incompatibilidade no compilador: os
argumentos e registros de RADV são selecionados para o frontend GFX10.3, mas
ACO seleciona o protocolo POPS de GFX11 ao mudar o encoding da ISA. O kernel
MGFX2 publicado mantém os campos antigos `LOAD_COLLISION_WAVEID` e
`POPS_OVERLAP_NUM_SAMPLES`. A experiência desta rodada separa o protocolo POPS
do encoding geral das instruções: usa o identificador de onda e a mensagem de
término antigos, mantendo o encoding GFX11 das instruções.

Essa hipótese foi comparada ao binário original com o teste novo e foi
rejeitada. O patch experimental não faz parte do driver entregue.

O controle no aparelho com o binário original otimizado, SHA-256
`be9474f98cf080e0bfdc4b9dc2e134dfbf9e9df5d18168c304b9960869a1de7a`,
também falhou com `coherent`: 4.096 de 4.096 pixels tiveram contagem e ordem
incorretas, com contagens finais entre 15 e 20 para 64 instâncias. O controle
sem interlock ficou entre 16 e 21. Nenhuma guarda mudou e os contadores de
faults da GPU não aumentaram. Portanto, a simples inclusão de `coherent` no
teste não recuperou o interlock do binário original. O resultado final usa
também a barreira explícita para o host.

O candidato com o protocolo de espera antigo, SHA-256
`01e7d3e1295aff5c3bc5acd5262dc69f826e49ae65d81433ccc3686678e1f58f`,
retornou zero em todos os contadores, enquanto os contadores da GPU avançaram
de GHG 140 para 141 e GTO 39 para 40. O runner interrompeu novos submits após
essa falha. As guardas permaneceram intactas, mas isso não torna o candidato
válido. A espera antiga não é uma correção comprovada do protocolo MGFX2.

Os quatro arquivos de ACO foram restaurados ao estado anterior. O diff
rejeitado foi preservado em
`reports/audits/extension-contract-20261020/rejected-pops.patch` para evitar
repetir a mesma tentativa. O resultado está em `interlock-device.json` nesse
mesmo diretório. O gate padrão da extensão permanece desligado; não há
promoção de suporte por pixel nem por amostra nesta rodada.

## Pageable device-local memory

[`VK_EXT_pageable_device_local_memory`](https://docs.vulkan.org/refpages/latest/refpages/source/VK_EXT_pageable_device_local_memory.html)
declara um contrato de paginação transparente e acrescenta
[`vkSetDeviceMemoryPriorityEXT`](https://docs.vulkan.org/refpages/latest/refpages/source/vkSetDeviceMemoryPriorityEXT.html)
para atualizar a prioridade de uma alocação existente. Ela não acrescenta RAM
física, nem representa uma instrução para ignorar o orçamento do sistema.

O código SGPU publicado permite swap por processo em `sgpu_swap.c`, mas o
`amdgpu_gem_op_ioctl()` disponível trata `GET_GEM_CREATE_INFO`, `SET_PLACEMENT`
e `CACHESYNC`; não fornece uma operação `SET_PRIORITY` por alocação. A prioridade
de uma lista de BOs ordena a validação da lista, enquanto a prioridade TTM
observada é inicializada em 1. Esses mecanismos não demonstram, por si só,
o contrato completo de paginação e prioridade dinâmica desta extensão.

Nenhum nome de extensão ou feature foi anunciado apenas para satisfazer uma
lista. A ausência desse caminho comprovado deve continuar explícita. Acrescentar
um setter que só muda um campo de userspace não comprovaria que os buffers
podem ser paginados com segurança sob pressão real de memória.

Fontes locais: `amdgpu_gem.c`, `amdgpu_bo_list.c`, `amdgpu_object.c` e
`sgpu_swap.c` em
`vendor/SM-S926B-opensource/SM-S926B_16_Opensource/Kernel/kernel/drivers/gpu/drm/samsung/gpu/sgpu/`.

## Progress marker

O nome exato `VK_EXT_progress_marker` não consta no `vk.xml` nem nos headers
locais. Também não foi encontrado no
[registro público oficial da Khronos](https://raw.githubusercontent.com/KhronosGroup/Vulkan-Docs/main/xml/vk.xml)
ou no
[`vulkan_core.h` oficial](https://raw.githubusercontent.com/KhronosGroup/Vulkan-Headers/main/include/vulkan/vulkan_core.h)
consultados nesta rodada. Sem comandos, estruturas e semântica registrados,
não há uma extensão interoperável com esse nome para implementar.

`VK_AMD_buffer_marker` já tem anúncio e implementação em RADV. Ela permite
marcar o progresso de comandos em memória; isso é diferente de garantir que
um jogo não feche ou de reduzir seu consumo de memória.

## Validação preparada

- `vk-interlock-contract-probe.c`: compilação Android AArch64 com NDK r29,
  `-O2 -Wall -Wextra -Werror`.
- `pops-order.vert`, `pops-order.frag` e controle sem interlock:
  `glslangValidator -V -O --spirv-val`.
- O controle original falhou em exclusão e ordem; o candidato causou um
  timeout da GPU e foi descartado. Nenhum dos dois passa o contrato do teste.
- A memória usada pelo teste foi pequena e o teste não executou jogos; seu
  resultado não estabelece a causa dos fechamentos relatados.
