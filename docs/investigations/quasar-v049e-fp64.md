# Correção FP64 na v0.4.9e

Na v0.4.9d, o compilador tratava `ffma` de 64 bits, mas deixava passar as
variantes `ffma_weak` e `fmad`. Uma dessas variantes podia ser convertida em
uma instrução FP64 nativa, que causou timeout e recuperação da GPU no
Xclipse 940. A v0.4.9e encaminha as três variantes à implementação inteira
de FMA antes da otimização do shader.

Um shader de teste no SM-S926B combinou divisão, FMA, raiz, soma,
multiplicação e subtração. Os seis resultados foram iguais aos esperados.
Outro shader processou 1.024 combinações de padrões de bits para divisão e
FMA, incluindo entradas finitas, subnormais, infinitos e NaNs geradas pelo
teste. As 2.048 comparações com os resultados da CPU passaram. O contador de
timeouts da GPU não aumentou durante esses testes. Um segundo shader comparou
raiz quadrada e FMA nos mesmos 1.024 conjuntos de entradas e também passou.
A implementação de divisão e FMA passou em 503.456 comparações no host.

Os testes acima foram repetidos usando a biblioteca presente no ZIP, cujo
SHA-256 é `990ab0c6ff123e36cf9270a939a6755bae27be0442d67862586bd023f98f795a`.
Os seis casos de filtragem mínima e máxima em BC1, BC2 e BC3 também passaram
nessa biblioteca. A temperatura da bateria ao final foi de 37,2 °C.

O SHA-256 do ZIP é
`f4ac4f4b69bc7c189514319ac35d0e221503d0521b24c345c20f8dae6204c997`.

A correção de filtragem da v0.4.9d permanece incorporada. Os testes específicos
de todos os formatos de imagem, jogos, queries e PGO ainda precisam ser feitos.
