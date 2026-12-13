# DXVK 3.2.1 e VKD3D-Proton 3.2 no Quasar

## Resultado no Xclipse 940

O RADV do Quasar 0.4.9M passou os requisitos Vulkan mínimos medidos para
DXVK 3.2.1 e VKD3D-Proton 3.2 com `QUASAR_BCN=1` e `QUASAR_RAM=1`. Ambos
anunciaram Vulkan 1.4.370, 256 bytes de push constants,
`VK_KHR_load_store_op_none`, descriptor indexing e as features obrigatórias
medidas. O modo RAM reportou heap de 2 GiB; o perfil padrão reportou 8 GiB.

## Escopo

- As sondas consultam requisitos e filas; não executam DXVK, VKD3D, CTS, um
  jogo ou o caminho de apresentação.
- O harness do 0.4.9M passou submissão e leitura nas quatro filas nos dois
  modos. A primeira execução em RAM parou porque o próprio harness assumia
  heap fixo de 8 GiB; corrigida a expectativa, as quatro filas passaram sem
  mudança no driver.
- A leitura de requisitos não valida conversões BCn, fidelidade visual ou
  estabilidade em cada jogo.
- O RDR1 chegou à tela de privacidade com o build Q de depuração. O pacote S
  ainda não foi validado no aparelho.

Temperaturas após as sondas foram registradas como evidência; o runner não
interrompe os testes por bateria ou temperatura da GPU.

## Evidência

Resultados brutos e executáveis estão em
[`data/devices/SM-S926B/2026-12-13-dxvk-vkd3d-compatibility`](../../data/devices/SM-S926B/2026-12-13-dxvk-vkd3d-compatibility/README.md).
A sonda de capacidades é [vk-dxvk-vkd3d-capabilities.c](../tools/vk-dxvk-vkd3d-capabilities.c);
o harness de filas é [vk-parity-probe.c](../tools/vk-parity-probe.c).

Referências: [requisitos do DXVK](https://github.com/doitsujin/dxvk/wiki/Driver-support),
[validação de dispositivo do DXVK v3.2.1](https://github.com/doitsujin/dxvk/blob/v3.2.1/src/dxvk/dxvk_device_info.cpp),
[requisitos do VKD3D-Proton 3.2](https://github.com/HansKristian-Work/vkd3d-proton/blob/v3.2/README.md)
e [validações de inicialização do VKD3D-Proton 3.2](https://github.com/HansKristian-Work/vkd3d-proton/blob/v3.2/libs/vkd3d/device.c).
