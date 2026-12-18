# Galaxy A55 — Quasar v0.4.9AN

## Memória

O caminho da 530 anunciava o heap local a partir do GTT compartilhado. O limite de tamanho já existente para a 940 não se aplicava à 530. A candidata passa a anunciar até 2.048 MiB por heap local na 530 quando a RAM total detectada é de até 9 GiB. A escolha de 2.048 MiB usa o valor conservador já disponível para a 940 como referência de teste. Ela ainda precisa ser avaliada no A55.

O orçamento retornado pelo Vulkan continua limitado ao tamanho anunciado. A alocação física segue a política anterior. O limite anunciado pode influenciar o tamanho dos pools criados pelo jogo, mas não impede o Android de encerrar o processo por pressão de memória. Não foram alterados os controles térmicos do sistema.

`RADV_XCLIPSE_HEAP_MB=0` desativa o limite anunciado. Um valor positivo até 65.536 define o tamanho máximo em MiB. `QUASAR_530_MEMORY_TRACE=1` registra os tamanhos originais e anunciados. A opção existente `QUASAR_MEMORY_LIMITS=1` também permite testar a estimativa de orçamento baseada em `MemAvailable` na 530. Ela permanece desativada por padrão.

## Imagem

As capturas de Control mostram contornos escuros nos olhos. O relato de RE Village menciona polígonos cinza. O teste anterior com `RADV_XCLIPSE_TEX4K=0` não eliminou os artefatos. Os avisos EOR3 e os fallbacks AIR também aparecem na sessão de referência funcional de RE Village.

A 530 passa a preferir os formatos decodificados para BC4–BC7. Isso evita os caminhos compactos que podem perder precisão quando habilitados. BC7 já usava RGBA por padrão em grande parte do caminho anterior, portanto essa mudança pode não alterar a cena problemática. O patch de wave64 da AM permanece ativo e pode ser comparado com `QUASAR_WAVE64_FALLBACK=0`. Os testes no PC validam a decodificação de referência e a política de memória. A amostragem e os shaders na GPU ainda precisam de comparação no aparelho.

`QUASAR_530_BCN_EXACT=0` restaura a seleção anterior de formatos. Para comparar, mantenha a mesma cena e altere uma opção por execução. Registre o nome do driver, os tamanhos de heap, o consumo do processo e as capturas dos artefatos.
