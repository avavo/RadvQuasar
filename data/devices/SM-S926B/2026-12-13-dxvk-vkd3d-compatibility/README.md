# Compatibilidade DXVK 3.2.1 / VKD3D-Proton 3.2

Sondas feitas em 13/12/2026 no Galaxy S24+ (SM-S926B, Xclipse 940). Os logs completos estão neste diretório.

O arquivo Quasar carregado nas sondas é o `vulkan.quasar.so` do pacote 0.4.9M, SHA-256 `e9bad6bb2494c8a06f9be8825e717ddd2bd0677e5107ade0372498a51f4efad3`.

## Resultado

| Caminho consultado | DXVK 3.2.1 | VKD3D-Proton 3.2 | Observação |
| --- | --- | --- | --- |
| RADV do Quasar 0.4.9M, `QUASAR_BCN=1` | PASS | PASS | API do dispositivo 1.4.370; push constants 256; heap de 8 GiB; requisitos e extensões medidos presentes. |
| RADV do Quasar 0.4.9M, `QUASAR_RAM=1` | PASS | PASS | Mesmas capacidades Vulkan; heap do perfil RAM de 2 GiB. |
| `libvulkan.so` do sistema com BCnShim v1.0.12 montado | FAIL | FAIL | O Wrapper enumera Vulkan 1.3.304, só 128 bytes de push constants, não lista `VK_KHR_load_store_op_none`, `VK_KHR_maintenance5`, `VK_KHR_maintenance6` nem `VK_EXT_descriptor_heap`. |

O campo `loader_api_version` é a versão oferecida pelo loader; para compatibilidade, use `device.0.api_version`, que é a versão reportada pelo dispositivo. A sonda não injeta extensões nem modifica propriedades.

## Evidências

- `quasar_bcn_1_m.txt` e `quasar_ram_1_m.txt`: consulta HAL direta ao binário `vulkan.quasar.so` extraído do pacote 0.4.9M. Ambos terminam com os gates mínimos DXVK e VKD3D em `PASS`.
- `bcnshim_default.txt`: consulta via `libvulkan.so` do sistema enquanto o módulo BCnShim estava montado e sem variáveis Quasar. Registra os limites e extensões do Wrapper e os gates em `FAIL`.
- `quasar_bcn_1_queues_m.txt` e `quasar_ram_1_queues_m.txt`: submissão Vulkan e leitura de retorno nas quatro filas, com `parity_probe=PASS`; confirma heap esperado de 8 GiB e 2 GiB, respectivamente.
- Os arquivos sem sufixo `_m` preservam uma medição anterior do pacote pré-0.4.9M.

Os probes usados são [`vk-dxvk-vkd3d-capabilities.c`](../../../../quasar/tools/vk-dxvk-vkd3d-capabilities.c) e [`vk-parity-probe.c`](../../../../quasar/tools/vk-parity-probe.c). O primeiro compara requisitos de dispositivo das versões fixadas; ele não executa DXVK, VKD3D, CTS, jogo ou caminho de apresentação. As sondas de fila não substituem testes de jogo.

Telemetria após as consultas no aparelho: bateria 37,5 °C, sensor G3D 43 °C. As temperaturas são registradas como evidência, sem corte automático de teste.

O usuário forneceu `BCnShim-v1.0.12.zip`, que contém o módulo binário sem o código-fonte do Wrapper. Não se deve anunciar pelo Shim uma extensão ou limite que o caminho não implemente. Para usar o perfil que passou no gate, defina `QUASAR_BCN=1` no container/perfil Winlator do jogo antes da inicialização Vulkan. `QUASAR_RAM=1` também passou os gates, mas escolhe o heap de 2 GiB.
