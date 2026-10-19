# Revisão do Quasar 0.4.6 MM Memory r2 — 19/10/2026

Revisão local do código, manifestos, pacote entregue e logs existentes. Esta
revisão não executou o jogo, sondas GPU nem mudanças no aparelho. O
[guia de configuração](../bcn-configuration.md) registra todos os seletores,
seus padrões e as dependências confirmadas com o usuário.
O [resumo verificável](../../reports/spiderman-mm-20261018/review-20261019.json)
registra hashes dos inputs e dos 96 logs locais, contagens e a reprodução no host.

## Identidade e escopo

| Item | Identidade |
| --- | --- |
| Base | Mesa 26.3.0-devel, `3c51dc0c602d6370e18ac1bfe7e6f6c68416fbbf` |
| Perfil | [vendored-mesa-spiderman-alias-20261018](../../quasar/radv-integration/vendored-mesa-spiderman-alias-20261018/source.json), 13.017 entradas verificadas |
| Biblioteca r2 | `14cb16130a4169d8f23d8e1b5a903abe4ce6b512ec83055fd494817ee3f21ed9` |
| ZIP r2 | `3e8ed9d17547a1314a5a871f6040d52e329d88492874714d1354ec569a204d28` |
| Biblioteca anterior MM Memory | `2596e9b9…`, preservada como primeira entrega |

O hash da biblioteca foi calculado diretamente do membro `vulkan.quasar.so`
do ZIP em Download. Os objetos JSON de `meta.json` e `validation.json` no ZIP
correspondem aos arquivos do pacote no repositório. O perfil de fonte passou
no verificador de 13.017 entradas. A presença dos nomes dos seletores na
biblioteca também foi conferida; o comportamento é descrito pelas funções
de seleção referenciadas no guia.

A primeira entrega corrige a ativação do alias e acrescenta ASTC para volumes
BC5. O r2 acrescenta identificação de carriers em cópias por imagem e referência
bilinear para BC7 sRGB na sonda. As configurações automáticas de RE4 são
herdadas da base R4 RE4 Auto. Wine, FEX, Wrapper, vkd3d e controles térmicos
não fazem parte deste ZIP.

## Evidência existente reexaminada

Os 96 logs locais de `artifacts/spiderman-mm-adb-20261018/controls-final2/`
contêm linhas de resultado: 50 terminaram em 0 e 46 em 1. Não foram encontrados
logs sem resultado ou saídas 137/139 nessa rodada. Os resultados interpretados
estão em [controls-final2.json](../../reports/spiderman-mm-20261018/controls-final2.json).

Os 46 retornos 1 incluem diferenças esperadas dos caminhos com perdas. O
avaliador usa tolerâncias para BC4/ASTC, comparação com BC3 sem alias para
os testes do alias, e somente registro de perdas para RGB9E5/EAC. Assim,
`96 PASS` é o resultado desses critérios, não 96 comparações exatas com o
formato original. Os seis contadores GPU permaneceram iguais durante os
controles; já eram não zero antes, portanto a alegação é ausência de delta.

Exemplos dos logs reais:

| Caso | Resultado bruto | Interpretação existente |
| --- | --- | --- |
| `default-bc4-tight` | exit 1; máximo R 2/255; média R 0,5677/255; guards 0 | Dentro do limite BC4 de dois níveis |
| `alias-bc7-blockcopy` | exit 1; máximos RGBA 177,215,215,17; médias 19,1389/19,3319/18,9834/1,1549 | Igual ao carrier BC3 sem alias, com perdas frente ao BC7 original |
| `mode2-eac-bc5-tight` | exit 1; máximos R/G 11/10; médias 2,1051/2,0691 | Perdas registradas, sem critério numérico de aprovação nesse ramo |
| `rgb9e5-bc6u-float` | exit 1; erro float absoluto máximo 96 | Perdas registradas, sem limite numérico de aprovação nesse ramo |

Os traces de [Miles Morales](spiderman-mm-memory-20261018.md) registram
5,51→4,84 GB de alocação GPU com mudanças de opções em execuções anteriores.
Não são um A/B do r2. FPS, memória de pico, estabilidade prolongada e aparência
no jogo com esta biblioteca exata continuam sem medição. CTS completo também
não foi executado.

## Pendências identificadas

### Escopo da marca de carrier em cópias parciais

Em [radv_meta_copy.c](../../mesa/src/amd/vulkan/meta/radv_meta_copy.c),
`xclipse_carrier_format` e `xclipse_carrier_epoch` pertencem à imagem inteira.
Uma cópia de uma imagem com alias marca o destino inteiro, embora as regiões
copiadas possam cobrir apenas um mip, camada ou retângulo. A decisão posterior
`carrier_blocks` também é calculada uma vez para todas as regiões.

Isso permite o seguinte cenário pelo fluxo do código: uma imagem UINT tem
blocos BC7 originais numa região; outra região recebe blocos BC3 de uma imagem
com alias; a imagem UINT inteira passa a ser marcada BC3; ao copiar a primeira
região para BC7 com alias, a conversão pode ser indevidamente dispensada.
É um problema de escopo identificado por inspeção, sem reprodução GPU nesta
revisão. Os controles `blockcopy` existentes fazem a ida e volta da área
inteira e não demonstram segurança para esse caso misto.

O acompanhamento é limitado à mesma gravação e janela sem draw, dispatch,
trace rays, clear de cor ou início de renderização. Leitura crua pela CPU e
cópia por buffer continuam devolvendo BC3 em uma imagem declarada BC7. O alias
permanece opt-in; esta revisão não declara sua compatibilidade geral.

### Aprovação indevida de falhas pelo avaliador

Em [evaluate-spiderman-alias-controls.py](../../quasar/scripts/evaluate-spiderman-alias-controls.py),
os ramos BC4, RGB9E5 e EAC podem terminar em PASS sem validar saída normal e
presença de estatísticas. A revisão executou o próprio avaliador no host,
substituindo somente a leitura dos arquivos por três entradas simuladas:

| Entrada simulada | Conteúdo completo | Resultado atual |
| --- | --- | --- |
| `default-bc4-tight.log` | `exit=139` | PASS |
| `mode2-eac-bc5-tight.log` | `exit=139` | PASS |
| `rgb9e5-bc6u-float.log` | `exit=137` | PASS |

Não houve acesso ao aparelho nesse experimento. Ele demonstra uma falha no
avaliador; a inspeção dos 96 logs reais não encontrou esses três problemas.
Também faltam limites de qualidade para RGB9E5/EAC, uma lista obrigatória de
casos e uma falha final de processo quando os critérios não são satisfeitos.
O avaliador permanece sem correção neste checkpoint, preservando a reprodução
do relatório original. O próximo gate deve rejeitar logs incompletos, crashes
e casos ausentes antes de avaliar perdas e referências.

### Reprodução e navegação

Os helpers `mesa-source.py` e `build-vendored-mesa.ps1` ainda têm o perfil
R4 RE4 Auto como argumento padrão. Onze entradas compiladas diferem desse
perfil; use explicitamente o perfil MM Memory, conforme o
[guia de build atualizado](../../quasar/BUILDING.md). A revisão atualizou as
entradas de documentação para apontar para 0.4.6 r2, preservando os relatórios
datados de 0.4.5 e anteriores.

Nenhuma nova rodada GPU foi necessária para documentar o estado existente.
Temperaturas continuam sendo evidência, sem pausas automáticas; os controles
Android/kernel permanecem fora das mudanças solicitadas.
