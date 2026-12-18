# Quasar 0.4.9AP para Galaxy A55

## Evidência da execução 0.4.9AO

O log de 15/12 às 15:42 confirma o carregamento da AO e a aplicação do limite de heap anunciado. No último registro, o driver informa 3.828 MiB alocados, pico de 3.832 MiB e 3.848 MiB em BOs. As imagens BC7 vinculadas somam 1.986 MiB e BC6 soma 445 MiB. Os contadores de imagens vinculadas podem se sobrepor às alocações e não devem ser somados ao total. O processo registrou 1.281 MiB em swap e 671 MiB de memória disponível no sistema. O trecho final não confirma um encerramento por falta de memória.

## Alteração experimental

No Xclipse 530, a AP usa um bloco ASTC 4x4 para amostragem de imagens BC7 2D e conserva o plano BC7 original para cópias e leitura dos bytes. O caminho de upload tem variantes próprias para BC7, com seleção separada do codificador de BC5. A capacidade ASTC 4x4 foi baseada no perfil TITAN do Jim. A codificação ASTC introduz perda de precisão e precisa ser avaliada visualmente no aparelho.

A representação teórica passa de 5 para 2 bytes por texel em imagens grandes, antes de alinhamento, mipmaps e outras despesas. A economia real depende das imagens e precisa ser medida. BC6 e o gerenciamento de orçamento da AO permanecem como estavam.

A opção `QUASAR_530_BC7_ASTC=0` restaura a representação RGBA8 de BC7. O identificador do cache inclui a opção. Reinicie o aplicativo entre mudanças.

## Validação

A compilação Android ARM64, os testes de host de decodificação BCn e layout de memória, a geração de blocos ASTC em host e a integridade do ZIP passaram. A execução com a AP no A55 chegou a renderizar a cena. No log de 15/12 às 16:38, o Machlator informou 21,6 FPS, período médio de quadro de 38,8 ms e GPU de 37,9 ms. Mais tarde registrou ausência de apresentação por 2,5 s antes da saída do jogo. O usuário ainda relatou árvores com textura corrompida e FPS ruim. Assim, a AP não está validada como correção visual ou de desempenho. O log também registra chamadas AIR sem suporte; esta mudança no driver não altera o tradutor AIR do Machlator.

Referência de hardware e implementação independente: https://github.com/JimVulkan/radv-xclipse
