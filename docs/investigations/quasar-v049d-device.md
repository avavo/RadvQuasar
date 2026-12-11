# Quasar v0.4.9d no Galaxy S24+

A correção da filtragem usa as dimensões extraídas do descritor da imagem.
Na v0.4.9c, a consulta de tamanho gerada após a etapa de lowering chegou ao
compilador sem ser convertida. Outra alteração substitui a instrução `flrp`,
que o ACO rejeitou nessa etapa tardia.

No SM-S926B com Android 17, a biblioteca do ZIP passou na comparação com a
referência de CPU para redução mínima e máxima em BC1, BC2 e BC3. Os seis
casos tiveram zero pixels fora da tolerância de dois níveis por canal. Também
passaram os casos BC1 de volume, filtro linear, gradientes e bias, com
`RADV_XCLIPSE_MINLOD=1`, `RADV_XCLIPSE_MINMAX=1` e
`RADV_XCLIPSE_FILTER3D=1` juntos. Esses casos não verificam MinLOD diferente
de zero ou interpolação linear entre fatias 3D.

O teste de FP64 usou entradas 1, 3 e −2 em um buffer Vulkan. Divisão, FMA,
raiz, multiplicação, soma e subtração produziram os valores esperados quando
executadas em shaders individuais. Um shader combinando divisão e FMA não
terminou. O registro do kernel identificou timeout em `fp64-probe`, seguido de
recuperação da GPU. A execução combinada segue em investigação. Os resultados
individuais não validam a implementação FP64 inteira.

O teste básico da v0.4.9d também passou para transferência e amostragem de
imagens de 64×64 até 1920×1080. Ele carregou o ICD diretamente. Os testes não
exercitaram jogos, AdrenoTools, interpolação 3D linear, vistas 2D de volumes,
RGB96 linear, formatos 4:2:2, imagens comprimidas lineares, queries herdadas
ou PGO. A temperatura registrada da bateria foi de 38,2 °C no início dos
testes e 36,5 °C depois deles. O contador de timeouts da GPU não aumentou
durante os testes de filtragem da biblioteca do ZIP.

- SHA-256 do ZIP `b7b4936ed4d9fadbe2d65cb8465a27f3b2ef874afd8867a14b0b5ce8499d2d58`
- SHA-256 da biblioteca `0a2d74e3006178db32102aa517c71b509d3404a66b58d4f357ee9d5f9ed1fa28`
