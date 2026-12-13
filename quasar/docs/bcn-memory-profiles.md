# Perfis de memória BCn

As variáveis são lidas quando o processo abre o Vulkan. No pacote 0.4.9M, sem variáveis de seleção, o BCnShim continua sendo o padrão. `QUASAR_BCN=1` ou `QUASAR_RAM=1` seleciona o RADV do Quasar. Qualquer perfil abaixo em `1` também seleciona o RADV, para que o perfil não seja ignorado pelo BCnShim.

No RADV, `QUASAR_BCN_FIDELITY=1` seleciona o caminho BC7 padrão 4×4 do Quasar e prevalece sobre os perfis compactos. Esse é o carrier de compatibilidade atual; não significa que a transcodificação BC7 para BC3 seja bit a bit idêntica. BC1/2/3 continuam na política existente e BC4/BC5 mantêm a política escolhida por `QUASAR_RAM`.

| Variável | Padrão | Efeito |
| --- | --- | --- |
| `QUASAR_BCN_FIDELITY` | `0` | `1` seleciona explicitamente o caminho BC7 padrão 4×4 e prevalece sobre os outros dois seletores. |
| `QUASAR_BCN_LOW_MEMORY` | `0` | `1` transcodifica BC7 para ASTC 8×8 em imagens 2D e 3D, usando cerca de 1/4 do armazenamento por bloco em relação a 4×4. |
| `QUASAR_BCN_EXTREME_MEMORY` | `0` | `1` usa ASTC 12×12 em imagens 2D, cerca de 1/9 do armazenamento. Imagens 3D ficam em ASTC 8×8; imagens 1D preservam o carrier padrão. |

Quando os três valores são `0`, vale o perfil já selecionado: BCnShim sem `QUASAR_BCN`/`QUASAR_RAM`, ou o perfil RADV correspondente a essas variáveis. Se os dois seletores compactos forem `1`, vence `QUASAR_BCN_EXTREME_MEMORY`. `QUASAR_BCN_FIDELITY=1` vence os dois. Use `0` ou `1`; outros valores são tratados como desligados.

Essas proporções descrevem somente o armazenamento BC7 no carrier ASTC comparado ao carrier 4×4; não representam a RAM total do jogo. Os perfis compactos têm perdas. Os testes sintéticos mostram diferenças contra a decodificação de referência; a aparência e o consumo total precisam ser conferidos no jogo. `QUASAR_BCN_EXTREME_MEMORY=1` ativa ASTC 12×12 explicitamente. Sem esse seletor, `QUASAR_RAM=1` preserva os carriers BC4/BC5 comprimidos sem forçar BC7 para 12×12.

Para desativar os carriers comprimidos do Quasar, `QUASAR_BCN_COMPRESSED=0` continua disponível depois de selecionar RADV. Esse caminho usou mais memória nos testes. Os perfis BC7 8×8/12×12 só existem no caminho Xclipse 940 com suporte ao carrier ASTC correspondente.

O limite de clock da GPU, piso de clock da CPU e prioridade de wakeup do EMS são controles do kernel/Samsung. Eles não são expostos por estas variáveis do driver e exigem um módulo root separado. O pacote Vulkan continua contendo somente `meta.json` e `vulkan.quasar.so`.
