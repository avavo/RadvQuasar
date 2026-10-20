# Configuração BC4–BC7 — Quasar 0.4.6 MM Memory r2

Conferido em 19/10/2026 no código e nos seletores presentes na biblioteca
`14cb16130a4169d8f23d8e1b5a903abe4ce6b512ec83055fd494817ee3f21ed9`.
O [pacote](../../packages/quasar940-adrenotools/quasar4-mm-memory-20261018/README.md)
identifica o ZIP entregue; a [revisão](../investigations/mm-memory-r2-review-20261019.md)
separa os resultados medidos dos limites ainda abertos.

As variáveis são lidas pelo processo do jogo. Configure no atalho/container do
Winlator e encerre e abra o jogo após mudar valores. Remover uma entrada do
atalho pode deixar o valor herdado do container; confira os dois locais.
Os exemplos abaixo não ativam logs.

O fonte posterior à r7 tem também [BC7→ASTC 8×8 opcional](../investigations/bc7-astc8-option-20261019.md).
Essa opção pertence ao candidato novo; não existe no ZIP r2 identificado acima.

```ini
QUASAR_BC7_ASTC_8X8=1
```

No [candidato de 20/10](../investigations/bc7-memory-preference-20261020.md), o trio
`QUASAR_BCN_COMPRESSED=2`, `RADV_XCLIPSE_BC7_ALIAS=1` e
`QUASAR_BC7_ASTC_8X8=1` dá preferência ao BC3 elegível para alias. Para usar
ASTC8 nesse candidato, deixe `RADV_XCLIPSE_BC7_ALIAS=0`. Essa regra restaura
a preferência de memória da r2 nas imagens compatíveis; não altera os padrões
globais nem comprova correção dos fechamentos dos jogos.

Nos ZIPs ASTC8/otimizado de 19/10, seu padrão é `0`. Quando ligada e com suporte ASTC nativo no 940, seleciona
ASTC 8×8 para BC7 UNORM/sRGB 2D/3D, com precedência sobre o modo e os seletores
BC7 abaixo. Os originais permanecem separados, sem alias BC3. O requisito
medido para uma imagem 4096² cai de 80 para 20 MiB; há perdas de qualidade.
Os padrões do pacote r2 continuam documentados a seguir.

## Padrões, sem variáveis extras

O [encoder BC6H→ASTC HDR experimental](../investigations/bc6h-astc-hdr-prototype-20261019.md)
foi testado isoladamente no host e em compute. A amostragem HDR nativa e a
qualidade geral continuam abertas; ele não altera os seletores desta página
e não possui variável ativa no driver.

| Textura da aplicação | Armazenamento usado |
| --- | --- |
| BC1–BC3 | Formato original, decodificação nativa |
| BC4 UNORM | Carrier BC3, canal R armazenado no bloco alfa |
| BC4 SNORM | R8 SNORM |
| BC5 UNORM 2D e 3D | Carrier ASTC 4×4; R/G recuperados de luminância/alfa |
| BC5 UNORM de outros tipos | RG8 UNORM |
| BC5 SNORM | RG8 SNORM |
| BC6H unsigned e signed | RGBA16F |
| BC7 UNORM e sRGB | RGBA8 UNORM ou sRGB correspondente |

Os quatro valores discutidos com o usuário já são padrão:

```ini
QUASAR_BC5_ASTC=1
QUASAR_BCN_COMPRESSED=1
QUASAR_BC6H_RGB9E5=0
RADV_XCLIPSE_BC7_ALIAS=0
```

Também são padrão `QUASAR_BC5_ASTC_3D=1`, `RADV_XCLIPSE_BC5_ALIAS=0`,
`RADV_XCLIPSE_BCSNORM_EXACT=0` e `RADV_XCLIPSE_BC7SRGB_RGBA8=0`.
Entradas explícitas só são necessárias para substituir um valor herdado ou
selecionar outra opção. BC7→ASTC está desabilitado neste pacote.

## Seletores e dependências

| Variável | Comportamento |
| --- | --- |
| `QUASAR_BCN_COMPRESSED=0` | BC4→R8; BC5→RG8 antes da seleção ASTC; BC6H→RGBA16F; BC7→RGBA8 |
| `QUASAR_BCN_COMPRESSED=1` | Padrão: BC4 UNORM→BC3; demais formatos como no modo 0 antes das opções ASTC/RGB9E5 |
| `QUASAR_BCN_COMPRESSED=2` | BC4 UNORM e BC7→BC3; BC4 SNORM→EAC R11; BC5 UNORM/SNORM→EAC RG11 antes das opções ASTC/exatas |
| `QUASAR_BC5_ASTC=1` | BC5 UNORM 2D/3D→ASTC nos modos 0, 1 e 2; tem precedência sobre RG8/EAC |
| `QUASAR_BC5_ASTC=0` | BC5 UNORM→RG8 nos modos 0/1, ou EAC RG11 no modo 2 |
| `QUASAR_BC5_ASTC_3D=0` | Desliga ASTC só para volumes BC5; volta a RG8 nos modos 0/1 ou EAC no modo 2 |
| `QUASAR_BC6H_RGB9E5=1` | BC6H unsigned→RGB9E5, com perda de precisão; BC6H signed permanece RGBA16F |
| `QUASAR_BC6H_RGB9E5=0` | Mantém RGBA16F para os dois BC6H |
| `RADV_XCLIPSE_BC7_ALIAS=1` | Com modo 2 e layout compatível, BC7 e o carrier BC3 compartilham a mesma área |
| `RADV_XCLIPSE_BC5_ALIAS=1` | Compartilha BC4 SNORM/BC5 com seus carriers EAC quando formato e layout permitem; não compartilha BC5→ASTC |
| `RADV_XCLIPSE_BCSNORM_EXACT=1` | No modo 2, mantém BC4 SNORM→R8 e BC5 SNORM→RG8, evitando EAC signed |
| `RADV_XCLIPSE_BC7SRGB_RGBA8=1` | No modo 2, mantém apenas BC7 sRGB→RGBA8 sRGB; BC7 UNORM continua BC3 |

`RADV_XCLIPSE_BC7_ALIAS=1` sozinho não muda BC7→RGBA8 para BC3. A dependência
é `QUASAR_BCN_COMPRESSED=2`. O alias fica inativo nos formatos mantidos em
RGBA8 pela opção sRGB. As flags de alias só compartilham planos com layouts
compatíveis; ativar uma flag não garante que toda imagem seja elegível.

## Combinações prontas

Para ativar RGB9E5 e BC7→BC3 com armazenamento compartilhado, o trio é:

```ini
QUASAR_BC6H_RGB9E5=1
QUASAR_BCN_COMPRESSED=2
RADV_XCLIPSE_BC7_ALIAS=1
```

BC5 UNORM continua ASTC pelo padrão. O modo 2 também seleciona EAC para
BC4/BC5 SNORM; acrescente `RADV_XCLIPSE_BCSNORM_EXACT=1` se quiser manter
essas variantes exatas. Acrescente `RADV_XCLIPSE_BC7SRGB_RGBA8=1` para manter
BC7 sRGB expandido. Essas exceções diminuem a economia de memória.

Para usar BC7→BC3 em uma área separada, com BC6H em RGBA16F:

```ini
QUASAR_BCN_COMPRESSED=2
RADV_XCLIPSE_BC7_ALIAS=0
QUASAR_BC6H_RGB9E5=0
```

Para expandir todos os BC4–BC7, desativando os carriers com perdas:

```ini
QUASAR_BCN_COMPRESSED=0
QUASAR_BC5_ASTC=0
QUASAR_BC6H_RGB9E5=0
```

Nesse último caso BC4 usa R8, BC5 RG8, BC6H RGBA16F e BC7 RGBA8. Não há
seletor geral de BC7 UNORM→RGBA8 dentro do modo 2; use modo 0 ou 1.

## Memória, qualidade e limites

[Tamanhos medidos](../../reports/spiderman-mm-20261018/image-size-mm-memory.txt)
para BC7 4096² com 13 mipmaps:

| Caminho | Memória solicitada pela imagem |
| --- | ---: |
| Original + RGBA8 | 106,75 MiB |
| Original + BC3 separado | 42,75 MiB |
| BC3 compartilhando o armazenamento | 21,375 MiB |

São requisitos de memória de uma imagem, não uma medição de RSS ou da economia
total de um jogo. Sem alias, a representação original continua retida; com
alias, o carrier substitui seus blocos. A conversão acontece no upload/cópia,
não a cada apresentação da tela.

BC4→BC3 e BC5→ASTC têm perdas medidas no [R4](../investigations/bcn-r4-20261017.md).
BC7→BC3 e RGB9E5 também perdem qualidade. Nos padrões aleatórios do controle
BC7 `blockcopy`, o erro médio RGB foi próximo de 19/255 e o máximo chegou a
215/255. O controle RGB9E5 float registrou erro absoluto máximo de 96 nas
amostras HDR; o avaliador atual não impõe um limite de qualidade nesse caminho.
Esses números não caracterizam todas as texturas de jogos.

O alias ainda altera o conteúdo dos blocos crus lidos pela CPU ou por buffer:
uma imagem declarada BC7 devolve blocos BC3. O r2 cobre a ida e volta por imagem
na mesma gravação e janela de comandos, com limites adicionais descritos na
[revisão](../investigations/mm-memory-r2-review-20261019.md). Permanece experimental.

`RADV_XCLIPSE_MEMORY_RESERVE_MB=2048` é uma opção separada de orçamento de
memória, com teto de 2048 MiB; não seleciona compressão, não reserva fisicamente
2 GiB nem elimina o risco de o Android encerrar o jogo por pressão de memória.
RGB9E5 é armazenamento HDR e não habilita HDR10 na tela nem recupera precisão
perdida. O RGB9E5 opcional não substitui BC6H signed.

## Fontes da configuração

- [Modo 0/1/2 e formatos expandidos](../../quasar/include/quasar_bc_format.h).
- [Precedência ASTC, RGB9E5 e exceções signed/sRGB](../../mesa/src/amd/vulkan/radv_formats.c).
- [Padrões, flags de alias e orçamento](../../mesa/src/amd/vulkan/radv_physical_device.c).
- [Pares de alias, layouts e composição de swizzle](../../quasar/include/quasar_bc_layout.h).
- [Resultados e limites de validação do r2](../investigations/mm-memory-r2-review-20261019.md).
