# RE2 DX11: padrão de compilação aprovado pelo usuário

Estado em 10/10/2026: **4 threads como padrão do perfil RE2 DX11**.
O usuário pediu para manter quatro threads. Na reconexão ADB, o contêiner
tinha `dxvk.numCompilerTheads=4` (sem `r`), e o atalho não sobrescrevia
essa opção. O nome incorreto é ignorado pelo DXVK. Corrigimos somente o
atalho DX11 para `dxvk.numCompilerThreads=4`, mantendo as demais opções.
Os logs e threads de processos novos confirmaram quatro compiladores.
Não atribuir o benefício relatado anteriormente a quatro workers sem essa
confirmação. Ainda não há medição pareada suficiente de ganho de FPS/RAM.
O ICD r6 e o ZIP permanecem iguais.

## Evidência

O log DX11 anterior à correção informa `DXVK: Using 10 compiler threads`
e GPL ativo; os logs novos informam `Using 4 compiler threads`.
O fonte upstream 2.7.1 usa todos os núcleos por padrão; o patch oficial
GPLAsync 2.7.1-1 preserva esse mecanismo. Os workers têm prioridade baixa,
confirmada no aparelho por NI=6. As amostras de `r6-dx11-return-threads.txt`
já mostram os dez workers ociosos: não medem os picos relatados pelo usuário
nem permitem atribuir todo o FPS baixo à compilação. As sessões anteriores
também tiveram limitação térmica da GPU.

O cache Mesa persistente em HOME/.cache passou de 405.428 KiB (~396 MiB)
na coleta anterior para 426.408 KiB (~416 MiB), com limite de 512MB.
A reutilização dos shaders internos BCn foi
confirmada em processos novos; a taxa de acerto dos pipelines do RE2 ainda
não foi medida. Tamanho total não prova saturação ou descarte de entradas.

O state cache foi removido do DXVK 2.7 e do GPLAsync 2.7-1. `asyncCache`
no launcher e `DXVK_STATE_CACHE_PATH` não restauram esse recurso no
GPLAsync 2.7.1-1. Não confundir o state cache antigo com o cache Mesa.

## Configuração padrão

Adicionar somente esta variável ao atalho **DX11**:

```text
DXVK_CONFIG=dxvk.numCompilerThreads=4
```

O valor não contém espaços, conforme o parser EnvVars do Winlator.
DXVK aceita a opção sem espaços ao redor de `=` e lê o ambiente após
o arquivo de configuração. Se DXVK_CONFIG já contiver outras opções,
preservá-las e separar esta opção com `;`.

Quatro threads reduzem a concorrência de compilação. A hipótese é diminuir
os picos de CPU, memória temporária e aquecimento enquanto o RE2 joga.
Pode aumentar o tempo até a fila de shaders terminar e piorar a espera por
um shader urgente. Não constitui ganho medido de FPS ou RAM.

O script [select-dx11-compiler-threads.sh](../../../data/devices/SM-S926B/2026-10-10-re2-dx11-bcn-41/raw/select-dx11-compiler-threads.sh)
localiza o atalho pelo executável, exige um único resultado e r6 selecionada,
faz backup e altera somente essa opção em DXVK_CONFIG. Preserva o perfil
de entrada, FEX 1/0/0, BCn, sombras, DX12 e demais opções. Usa `4` quando
chamado sem parâmetro; `6` permite comparação e `0` retira a sobrescrita.
Se o RE2 estiver aberto, informa que a configuração salva só valerá na
próxima abertura manual; não inicia ou encerra processos. O seletor de
depth/compact DX11 também conserva 4 threads nos próximos ajustes.

`Using 4 compiler threads` já foi confirmado no log e no processo.
Comparar a mesma cena, com temperatura
semelhante, incluindo uma segunda passagem e uma segunda abertura sem
trocar driver. Observar duração da compilação e picos no gráfico de
frametime, além do FPS depois que os workers terminarem. Se a fila ficar
muito demorada, comparar 6 threads mantendo as outras opções iguais.

GPL continua no modo Auto e Async continua desligado. O modo GPL=True
remove a compilação de pipelines otimizados, podendo diminuir desempenho
de GPU; Async pode omitir draws enquanto compila. Essas opções não foram
misturadas no primeiro teste, especialmente com o defeito de sombras
ainda aberto. O limite do cache não foi aumentado sem evidência de descarte.

## Descritores e quedas periódicas na sessão atual

Foi testado `dxvk.enableDescriptorBuffer=True`, preservando o ID Samsung,
o driver e as quatro threads. A configuração Auto do DXVK 2.7.1 não
aprova esse driverID por padrão. Antes da partida, seis controles no
loader/Wrapper instalado passaram: sets/buffer × SSBO64, imagem1 e
imagem64, todos com bytes corretos, guards intactos e contadores SGPU
inalterados. Isso valida os casos pequenos, sem demonstrar desempenho
ou correção de todos os draws do RE2.

O log confirmou a extensão ativa, heaps de 32 KiB/8 MiB e quatro workers.
O usuário fechou aquela sessão manualmente; não foi um crash. Depois
relatou aviso de compilação e quedas periódicas mesmo parado.

Na sessão seguinte (PID 16553), duas janelas com 30 amostras cada tiveram
**zero incremento de CPU nos quatro workers** e nenhum crescimento do
cache. A primeira ficou sem timestamps porque `/proc/uptime` é negado
ao UID do aplicativo; o sampler foi corrigido para `date`. A segunda
durou **35,45 s**. O swap do processo passou de 310.608 para 436.672 KiB,
o RSS de 1.452.024 para 1.319.500 KiB; não houve major faults nas threads
comuns aos extremos. Essa troca RSS/swap não é prova de economia de RAM.
O Android estava em estado térmico 2, superfície ~42,5–43 °C; clocks da
GPU variaram. Os contadores SGPU de erros permaneceram zero.

As capturas mostram 23,3/27 FPS e depois 9,2/9,9 FPS, em pontos diferentes
da escada do RPD, sem aviso de compilação. Não são benchmark pareado,
e a captura final é posterior à janela amostrada. A compilação constante
não foi reproduzida nesses intervalos; não atribuir todas as quedas a ela.

Para o próximo controle, `enableDescriptorBuffer=True` foi removido do
atalho, preservando quatro workers, GPL Auto, Async desligado, FEX,
BCn, gráficos, sombras e cache. O HUD recebeu somente o item `pipelines`
para observar os contadores. O jogo em execução não foi reiniciado;
a mudança vale na próxima abertura manual.

O usuário reabriu (PID 22424), e o log confirmou `descriptorBuffer=0` e
quatro compiladores. Outra janela de 36,13 s teve workers sem incremento
de CPU, cache estável em 426.424 KiB e swap do processo em zero. Nas duas
capturas, os contadores ficaram em 150 pipelines / 2.675 shaders; FPS
21,4 e depois 28,3, em câmeras distintas. O usuário informou **nenhuma
diferença** nas quedas. Não promover descritores como otimização e não
concluir economia de RAM com base em processos de idades diferentes.

Um rastreio Perfetto completo de 14,98 s, sem erros de importação,
registrou GPU entre 315 e 600 MHz, média ponderada ~491 MHz. O Android
atingiu status térmico 4, superfície 47,3 °C. Foram medidos 392 intervalos
de apresentação do frontend, média 37,92 ms e máximo 49,60 ms; nenhuma
pausa >50 ms foi reproduzida nessa janela. Não confundir essa cadência
do frontend com benchmark independente do executável RE2. Os workers
CPU mais ocupados já rodavam quase inteiramente nos núcleos 4–8;
afinidade não foi alterada. A limitação térmica é uma contribuição
importante ao desempenho dessa sessão, sem provar a origem de todos os
picos relatados. Reproduzir o pico com o aparelho frio antes de comparar
uma nova alteração de desempenho.

A primeira captura Perfetto usou ring buffer 16 MiB e reteve só 6,86 s;
por isso foi repetida com buffer 64 MiB, duração 15 s e DISCARD. O buffer
foi liberado ao encerrar a coleta. O simpleperf do sistema falhou ao
configurar uma propriedade sob o UID do app, antes de gravar amostras;
não atribuir a ele um perfil CPU válido. Não foi alterada a proteção
térmica nem a configuração de permissões do Android. Análise do Perfetto
realizada localmente com a ferramenta oficial v58.2, sem enviar o trace.

No fonte, GPL Auto também compila variantes otimizadas em segundo plano.
`enableGraphicsPipelineLibrary=True` evita essa etapa, mas pode diminuir
o desempenho da GPU. O script `select-dx11-gpl-optimization.sh` foi
preparado com retorno a Auto; **True não foi aplicado** porque a coleta
atual não mostrou carga de compilação. O aviso do HUD conta tarefas
pendentes, incluindo consultas ao cache, e fica visível por um tempo
mínimo; sozinho não comprova compilação custosa ou cache perdido.

Não ligar `RADV_DEBUG=psocachestats` neste build para medir hits: r6 inclui
`RADV_DEBUG` na identidade do cache, e isso causaria cache frio. Não apagar
o cache nem trocar o driver durante a comparação.

Dados: `raw/r6-dx11-periodic-samples-summary.json`,
`raw/quasar-re2-r6-periodic-dx11{-timed}-20261010/`,
`raw/descriptor-true-periodic-logs/` e `raw/r6-periodic-thermal.txt`, sob
`data/devices/SM-S926B/2026-10-10-re2-dx11-bcn-41/`.
O retorno a Auto está em `raw/r6-dx11-descriptor-auto-samples-summary.json`;
o rastreio completo e queries em `raw/quasar-re2-periodic-full-20261010.pftrace`
e `raw/r6-dx11-execution-trace.{sql,csv}`.

## Fontes consultadas

- [DXVK 2.7.1: configuração do compilador e GPL](https://raw.githubusercontent.com/doitsujin/dxvk/v2.7.1/dxvk.conf).
- [DXVK 2.7: remoção do state cache](https://github.com/doitsujin/dxvk/releases/tag/v2.7).
- [GPLAsync 2.7.1-1: opções e remoção do state cache](https://gitlab.com/Ph42oN/dxvk-gplasync/-/raw/v2.7.1-1/README.md).
- [Patch GPLAsync 2.7.1-1](https://gitlab.com/Ph42oN/dxvk-gplasync/-/raw/v2.7.1-1/patches/dxvk-gplasync-2.7.1-1.patch).
- [EnvVars do Winlator](https://github.com/StevenMXZ/Winlator-Ludashi/blob/4.1/app/src/main/java/com/winlator/cmod/core/EnvVars.java).
- [DXVK 2.7.1: variantes otimizadas](https://raw.githubusercontent.com/doitsujin/dxvk/v2.7.1/src/dxvk/dxvk_graphics.cpp).
- [DXVK 2.7.1: indicador de tarefas](https://raw.githubusercontent.com/doitsujin/dxvk/v2.7.1/src/dxvk/hud/dxvk_hud_item.cpp).
