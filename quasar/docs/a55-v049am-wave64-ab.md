# Xclipse 530 — Quasar v0.4.9AM

## Teste de wave64

O patch recebido permite alternar `QUASAR_WAVE64_FALLBACK` também na Xclipse 530. O padrão permanece `1`, com a alternativa baseada em readlane. Com `0`, o compilador pode usar o caminho nativo de permutação. A opção participa da identidade do cache de pipelines, e a identidade da 530 foi atualizada para separar esta versão das anteriores.

A emulação inicializa o destino com o valor de entrada antes de selecionar as lanes. Isso torna definido o valor usado quando nenhuma seleção escreve no destino. Índices fora do intervalo não têm resultado definido pelas operações de shuffle do SPIR-V. A alteração não garante o comportamento de wrap de `ds_bpermute`.

Para comparar no Machlator, execute a mesma cena com a variável ausente e depois com `QUASAR_WAVE64_FALLBACK=0`. Feche e reabra o aplicativo entre as execuções para que o driver leia a variável novamente. Registre os logs e capturas de Control ou RE Village em cada execução. O caminho nativo pode apresentar corrupção visual.

## Memória e validação

O relatório do A55 descreve encerramento por baixa memória em RE Village. A política de heap e orçamento foi mantida nesta versão para isolar a comparação de wave64. O limite anunciado e o uso efetivo precisam ser medidos no aparelho para avaliar uma alteração de memória. O teste de memória do jogo continua pendente.

A biblioteca Android ARM64 foi compilada e o ZIP foi verificado no host. O teste de política ISA passou em 1.024 casos. O comportamento gráfico e o consumo de memória no A55 ainda precisam de validação no aparelho.
