# DXVK 3.2.1 e VKD3D-Proton 3.2 no Quasar

## Resultado no Xclipse 940

O RADV do Quasar 0.4.9M passa os requisitos obrigatórios de dispositivo do DXVK 3.2.1 e do VKD3D-Proton 3.2 quando selecionado diretamente. A sonda lê as features e limites reais do aparelho; não injeta extensões nem altera os valores anunciados pelo driver. Isso valida o gate mínimo de criação do dispositivo, não a compatibilidade de todos os jogos ou de cada recurso opcional.

No teste direto, o aparelho anunciou Vulkan 1.4.370, fila gráfica, 256 bytes de push constants, `textureCompressionBC`, descriptor indexing e todas as features obrigatórias das versões citadas. O VKD3D também recebeu limites de 8.388.606 para cada classe obrigatória de descritores update-after-bind, acima do mínimo de 1.000.000. `VK_EXT_descriptor_heap`, `VK_EXT_descriptor_buffer` e `VK_EXT_mutable_descriptor_type` estão disponíveis e suas features consultadas estão ativas.

O VKD3D-Proton 3.2 exige Vulkan 1.3, descriptor indexing com pelo menos 1.000.000 de descritores update-after-bind por tipo aplicável, `samplerMirrorClampToEdge`, `shaderDrawParameters`, `VK_EXT_robustness2` e `VK_KHR_push_descriptor`. Além da lista resumida no README, o código de inicialização v3.2 aborta se `maintenance5` ou `maintenance6` não estiverem disponíveis; ele só consulta essas features quando as extensões correspondentes são anunciadas. Por isso, a sonda exige os dois nomes e as duas features. O Quasar passou os requisitos obrigatórios e expõe `VK_EXT_descriptor_heap`, `VK_EXT_descriptor_buffer` e `VK_EXT_mutable_descriptor_type`.

## Erro de inicialização do RDR1

O log de inicialização do RDR1 identifica o `Wrapper(Samsung Xclipse 940)` e recusa explicitamente `VK_KHR_load_store_op_none`. Também medi o caminho padrão atual diretamente pelo `libvulkan.so` do aparelho com o BCnShim montado: além dessa extensão, ele não expõe `VK_KHR_maintenance5`, `VK_KHR_maintenance6` nem `VK_EXT_descriptor_heap`; anuncia Vulkan 1.3.304 e só 128 bytes de push constants. DXVK 3.2.1 requer 256 bytes quando não há descriptor heap. O VKD3D-Proton v3.2 não consegue consultar as features maintenance5/6 pelo caminho de extensão porque o Wrapper não enumera essas extensões. Assim, apenas acrescentar o nome `VK_KHR_load_store_op_none` ao Shim não resolveria os bloqueios medidos.

O BCnShim permanece como padrão global, conforme pedido. O pacote `BCnShim-v1.0.12.zip` enviado contém o binário do módulo, sem o código-fonte da implementação do Wrapper para adicionar e validar essas capacidades. Para o RDR1, selecione o RADV do Quasar nas variáveis do perfil do jogo, antes de abrir o Vulkan:

```text
QUASAR_BCN=1
```

`QUASAR_BCN=1` seleciona o RADV do Quasar sem trocar para o preset de heap reduzido. `QUASAR_RAM=1` também seleciona o RADV e passa os mesmos requisitos Vulkan, com o heap do perfil RAM de 2 GiB. A validação do DXVK/VKD3D não certifica as conversões de textura BCn ou a fidelidade visual de cada jogo.

## O que foi testado

- Sonda no RADV do pacote Quasar 0.4.9M, nos modos `QUASAR_BCN=1` e `QUASAR_RAM=1`: requisitos mínimos do DXVK 3.2.1 e VKD3D 3.2 passaram. Ambos anunciaram Vulkan 1.4.370, 256 bytes de push constants, `VK_KHR_load_store_op_none`, descriptor indexing com limites acima do mínimo, e todas as features obrigatórias medidas.
- Sonda do `libvulkan.so` do sistema com o BCnShim montado: DXVK 3.2.1 e VKD3D 3.2 falharam no gate mínimo pelas diferenças descritas acima. O loader informa 1.4.0, mas o dispositivo Wrapper informa 1.3.304; são valores distintos.
- Harness Vulkan no 0.4.9M: submissão e leitura passaram nas quatro filas nos dois modos. O teste confirmou o heap esperado de 8 GiB no modo BCN e 2 GiB no modo RAM.
- A primeira execução do harness no modo RAM parou antes da submissão porque o próprio teste presumiu 8 GiB fixos. Corrigi a expectativa para considerar `QUASAR_RAM=1` e `RADV_XCLIPSE_HEAP_MB`; depois disso os quatro queues passaram. O driver não precisou de alteração.
- A inicialização do RDR1 ainda precisa ser repetida no Winlator com `QUASAR_BCN=1` no perfil desse jogo. A sonda Vulkan não executa DXVK, VKD3D nem um jogo D3D12; portanto não prova compatibilidade de cada jogo ou caminho opcional.
- Temperaturas registradas após os testes: bateria 38,6 °C e GPU 47 °C. O aparelho permaneceu conectado, sem reboot durante as sondas.

## Limite da afirmação de compatibilidade

O perfil RADV do Quasar passa os requisitos de Vulkan obrigatórios medidos para as versões citadas. O perfil padrão BCnShim não passa. Não posso afirmar compatibilidade “100%”: DXVK e VKD3D não certificam todas as combinações Android/Winlator, e há recursos D3D, apresentação e comportamento por jogo que exigem testes reais. O upstream do DXVK não lista drivers gráficos móveis/Android entre os drivers Linux oficialmente suportados.

## Evidência

Os resultados brutos do aparelho e os dois executáveis usados estão em [`data/devices/SM-S926B/2026-12-13-dxvk-vkd3d-compatibility`](../../data/devices/SM-S926B/2026-12-13-dxvk-vkd3d-compatibility/README.md). A sonda de capacidades é [vk-dxvk-vkd3d-capabilities.c](../tools/vk-dxvk-vkd3d-capabilities.c); o harness de filas é [vk-parity-probe.c](../tools/vk-parity-probe.c).

Referências primárias: [requisitos do DXVK](https://github.com/doitsujin/dxvk/wiki/Driver-support), [validação de dispositivo do DXVK v3.2.1](https://github.com/doitsujin/dxvk/blob/v3.2.1/src/dxvk/dxvk_device_info.cpp), [requisitos do VKD3D-Proton 3.2](https://github.com/HansKristian-Work/vkd3d-proton/blob/v3.2/README.md) e [validações de inicialização do VKD3D-Proton 3.2](https://github.com/HansKristian-Work/vkd3d-proton/blob/v3.2/libs/vkd3d/device.c).
