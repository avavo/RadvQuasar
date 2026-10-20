# BCn: pico na preparação concorrente — 20/10/2026

Foi reproduzido e corrigido um pico temporário de memória de processo na
preparação concorrente das pipelines internas de conversão. Não foi
demonstrada a causa dos encerramentos de RE4, RE8, RE9 ou outros jogos.
Esta rodada não executou jogos nem coletou logs de jogos.

## Causa encontrada no código

`quasar_bc_pipeline()` consultava o cache, compilava em caso de ausência e
só depois publicava a pipeline. A publicação elimina objetos duplicados,
mas várias threads podiam compilar a mesma pipeline simultaneamente antes
da publicação. A memória temporária de todas essas compilações coexistia.
O crescimento acompanhava o número de threads e caía após a preparação.

A correção usa o mutex `meta_state.mtx` já inicializado pelo dispositivo.
Depois de obter o mutex, consulta novamente o cache. Apenas uma criação
interna BCn ocorre por vez por dispositivo. Pipelines já presentes continuam
retornando antes do novo bloqueio. O mutex é liberado também se a criação do
módulo ou da pipeline falhar.

Somente `quasar/src/quasar_meta_bc.c` muda no código de produção. Os 34
programas SPIR-V embarcados, os formatos selecionados e cinco identidades de
cache consultadas permanecem iguais ao candidato BC7 de memória anterior.
O anúncio das extensões e os controles Android/kernel não mudam.

## Preparação concorrente: comparação pareada

Cada processo cria um dispositivo novo. Threads com command pools próprios
começam o primeiro upload juntas. A submissão à fila ocorre numa única thread
após concluir as gravações; uma fence limita a espera a 15 segundos. O cache
de shaders em disco foi desativado para medir a preparação a frio. O cache
interno em memória continua funcionando.

A comparação principal usa o candidato anterior, SHA-256
`1ec21e2658fd0e6882c6bd5b3377bd30f781f1c6be164e271caa4d33e5037f37`,
e a correção, SHA-256
`4620d259615c736172f636e39756bbee8c35faed6d93d9f075820501cf15734a`.
O comportamento também foi observado inicialmente no binário 0.4.7 fornecido.

| Preparação a frio | Threads | Pico do processo antes | Depois |
| --- | ---: | ---: | ---: |
| BC4 → BC3 | 8 | 21,36 MiB | 20,16 MiB |
| BC5 → ASTC 4×4 | 8 | 137,62 MiB | 41,15 MiB |
| BC6H unsigned → RGBA16F | 8 | 196,52 MiB | 49,07 MiB |
| BC7 → BC3 com alias | 8 | 941,13 MiB | 173,93 MiB |
| BC7 → ASTC 8×8 | 8 | 202,52 MiB | 52,80 MiB |
| Seis formatos misturados | 6 | 315,89 MiB | 175,32 MiB |

São valores `VmHWM` do processo nativo de teste, não RAM total de um jogo,
memória exclusiva do compilador ou alocação GPU. Não se devem somar esses
contadores aos contadores GPU como se fossem conjuntos independentes.
As treze comparações pareadas passaram; blocos lidos de volta e guardas
coincidiram. A leitura crua cobre um bloco por imagem, não toda a qualidade
visual dos formatos com perdas.

Há um custo para a primeira utilização de formatos diferentes: no caso misto,
a preparação passou de 1,961 s para 4,946 s. Para oito threads pedindo a mesma
conversão BC7/BC3, caiu de 3,703 s para 1,344 s por eliminar trabalho duplicado.
Esses tempos são desta rodada, sem repetição estatística; não são FPS de jogo.

## Vazamento, uploads pendentes e amostragem

Foram executadas três séries adicionais:

- Cópias e memória: nove processos, 1.836 texturas BC4–BC7 nas bibliotecas r2,
  0.4.7 e candidato anterior, incluindo alternativas ASTC8 e RGBA.
- Cópias, memória e amostragem real das texturas convertidas: outros nove
  processos, 1.836 texturas e 179.712 amostras RGBA.
- Biblioteca corrigida: três processos, 612 texturas e 59.904 amostras RGBA.

Os casos grandes mantêm doze texturas e uploads pendentes antes da espera,
com dimensões 2048², seis mipmaps e duas camadas, por 24 ciclos. Os casos
pequenos usam dimensão ímpar 257² e oito mipmaps. As guardas incluem prefixo
e sufixo da alocação que contém cada imagem, buffers de entrada e saídas.
Uma thread amostra memória do processo e o contador GPU a cada 10 ms.

Não houve crescimento acumulado da memória GPU residual nos casos corrigidos:
o caso grande voltou a 2.441.216 bytes depois de liberar os recursos em todos
os ciclos. RSS mais swap também permaneceu dentro do limite da sonda, com
variação de poucos KiB nos casos corrigidos. Leituras repetidas das mesmas
entradas permaneceram estáveis, sem violação das guardas verificadas.
Isso não exclui vazamentos em outras operações ou cargas prolongadas.

Na carga grande, o pico de alocação GPU acompanhada ficou perto de 623,5 MiB
no alias, 634,5 MiB no ASTC8 e 794,5 MiB no controle RGBA. São cargas de teste
completas com vários formatos, entradas e recursos auxiliares. A mudança do
mutex não reduz o armazenamento residente de cada textura.

Os seis contadores GPU amostrados não aumentaram: GHG=141, GPF=101, GTO=40,
demais zero. São contadores históricos não zero. GPU 32–54 °C, sem corte
automático por temperatura ou bateria. O aparelho informa cerca de 11 GiB
utilizáveis; o aparelho de 8 GB do relato não foi testado.

## Limites da conclusão

O pico de compilação duplicada é um defeito reproduzido. Pode consumir a
margem disponível num aparelho sob pressão. Não foi comprovado que uma
execução relatada passou por esse caminho ao fechar. Pipelines da aplicação,
Wine, FEX e VKD3D têm outros consumos que esta correção não limita.

Os testes não demonstraram um vazamento intenso nessas sequências nem uma
falha causada pelo fator de compressão ASTC8. Tampouco certificam todos os
uploads parciais, cópias entre imagens, filas, dados ou tempos de sessão.

## Reprodução e build

Use `quasar/scripts/build-bcn-memory-probes.ps1` com um diretório novo.
Ele compila e valida o shader de amostragem e produz duas sondas AArch64.
Os binários reconstruídos por esse script coincidiram byte a byte com as
sondas da comparação final.

Argumentos da sonda concorrente:
`vk-bcn-parallel-prepare-probe <icd.so> <1..8 threads> <bc4|bc5|bc6|bc7|mixed>`.
Argumentos da sonda de ciclos:
`vk-bcn-inflight-memory-probe <icd.so> <lado> <ciclos> <pendentes> <mipmaps> <camadas>`.
Exemplo grande: `2048 24 12 6 2`.

O perfil `vendored-mesa-bcn-prepare-memory-20261020/source.json` fixa 13.049
entradas. A biblioteca veio de um rebuild incremental de sete etapas sobre
a build Android existente; não é uma segunda build limpa. As quatro fontes
de produção do experimento interlock anterior foram restauradas antes desse
rebuild. Nenhum patch interlock rejeitado faz parte do candidato.

As evidências estruturadas, hashes e fontes congeladas das primeiras sondas
estão em `reports/bcn-prepare-memory-20261020/`. O ZIP candidato herda as opções
e a preferência BC7 do candidato anterior; não exige variável nova.
