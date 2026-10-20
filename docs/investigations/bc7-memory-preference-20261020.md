# Memória BC7 e fechamentos relatados — 20/10/2026

O candidato resolve um conflito entre três opções explícitas. Não estabelece
a causa dos fechamentos relatados em RE4 Remake, RE8, RE9 e outros jogos,
nem comprova estabilidade prolongada nesses jogos ou em um aparelho de 8 GB.
Não foram coletados logs de jogos, logcat, bugreports ou dumps.

## Bibliotecas comparadas

Os arquivos fornecidos foram lidos como dados, sem executar seu conteúdo.

| Arquivo fornecido | SHA-256 da biblioteca |
| --- | --- |
| Quasar-v0.4.6-MM-Memory-r2 (1).zip | `14cb16130a4169d8f23d8e1b5a903abe4ce6b512ec83055fd494817ee3f21ed9` |
| Quasar-BC7-ASTC8-Experimental-20261019.zip | `32fed8c3d69cb87cca29a3d3c23de3f37f0bb654e098351268de601f6918ccbb` |
| Quasar-ASTC-Otimizado-Experimental-20261019.zip | `be9474f98cf080e0bfdc4b9dc2e134dfbf9e9df5d18168c304b9960869a1de7a` |

O último ZIP foi reempacotado: seu `meta.json` identifica
`Quasar-v0.4.7-fix`, mas a biblioteca é exatamente a otimizada já registrada.
A estabilidade relativa da 0.4.6 é um relato do usuário; não foi convertida
em uma garantia ou medição de sessões de jogo nesta rodada.

## Conflito confirmado

O usuário confirmou estas três opções nas execuções que fecham:

```ini
QUASAR_BCN_COMPRESSED=2
RADV_XCLIPSE_BC7_ALIAS=1
QUASAR_BC7_ASTC_8X8=1
```

A 0.4.6 desconhece a opção ASTC8 e escolhe BC3 com alias. As duas bibliotecas
novas davam precedência a ASTC8, guardando também o original BC7. As consultas
no aparelho confirmaram os seguintes requisitos para uma imagem BC7 4096²:

| Seleção | Um nível | Treze mipmaps |
| --- | ---: | ---: |
| 0.4.6 com o trio: BC3 com alias | 16 MiB | 21,375 MiB |
| ASTC8/0.4.7 com o trio: original + ASTC8 | 20 MiB | 26,75 MiB |
| 0.4.7 com apenas ASTC8 desligado | 16 MiB | 21,375 MiB |
| Candidato com o trio | 16 MiB | 21,375 MiB |

ASTC8 usa 25% a mais que o alias nesse exemplo; o candidato reduz esses
20 MiB para 16 MiB, ou 20% em relação ao caminho ASTC8. Não são números da
RAM total do jogo, nem prova de OOM. O relato de 89% de uso, isoladamente,
não identifica a causa de um encerramento.

## Alteração no driver

`radv_bc_target_format()` resolve primeiro o armazenamento selecionado pelo
modo. Se ele for BC3/BC3 sRGB elegível para alias e o pedido de alias BC7
estiver ativo, essa preferência vence o pedido simultâneo de ASTC8. Assim,
o trio volta à seleção usada na 0.4.6.

ASTC8 continua disponível com `RADV_XCLIPSE_BC7_ALIAS=0`. Alias sozinho no
modo 0/1 não bloqueia ASTC8, nem força uma expansão para RGBA8. A exceção
explícita de BC7 sRGB→RGBA8 também não é tratada como um alias BC3 disponível.
BC4, BC5, BC6H, padrões globais e os 34 programas SPIR-V permanecem iguais
ao candidato otimizado anterior. Só dois arquivos de produção mudam.

A combinação conflitante recebe outro UUID de cache; o padrão, o alias sem
conflito e ASTC8 sem alias conservaram seus UUIDs nas consultas pareadas.
Os gates de formato e igualdade completa dos layouts continuam obrigatórios
antes de compartilhar armazenamento. Em uma imagem inelegível para alias,
BC3 separado pode ocupar mais que ASTC8; a regra respeita a preferência
solicitada e não promete minimizar toda imagem possível.

Alias BC7 permanece uma opção experimental com perdas e com a limitação
anterior de leitura crua: o carrier BC3 substitui os blocos originais.
O acompanhamento de cópias parciais continua com os limites da
[revisão r2](mm-memory-r2-review-20261019.md).

## Evidência e limites dos testes

A [evidência estruturada](../../reports/bc7-memory-preference-20261020/README.md)
registra:

- 24.576 combinações executando o corpo real do seletor no host: 96 mudanças
  intencionais e 24.480 resultados anteriores preservados.
- 54 processos nativos na biblioteca final: oito consultas de alocação,
  oito de cache, 17 pares de amostragem e quatro controles de memória.
- Os 17 pares devolveram bytes idênticos ao caminho de referência: quatro
  padrões, dez conflitos comparados ao alias anterior e três ASTC8 sem alias.
- Os 34 resultados brutos de qualidade CPU incluem quatro PASS e trinta FAIL
  devido às perdas já existentes, igualmente nos dois lados. O PASS da
  comparação significa igualdade pareada e guardas intactas; não qualidade
  exata frente ao formato original.
- Cada lado do controle final completou 12 ciclos/48 texturas e mais oito
  ciclos/48 texturas de 2048² com dados variados e seis mipmaps (288 uploads).
  A memória GPU residual ficou constante; o maior valor amostrado antes e
  depois dos submits foi 138.924.032 bytes nos dois lados.
- Os seis contadores de falha ficaram iguais durante a validação final:
  GHG=141, GPF=101, GTO=40, demais zero. Esses valores já existiam no início;
  não se afirma que o aparelho não possui histórico de falhas.
- GPU 34–49 °C, sem parada automática por temperatura ou bateria. Nenhum
  controle térmico Android/kernel foi alterado.

As guardas são de buffers das sondas; não provam ausência de qualquer escrita
fora de uma imagem. A amostragem de memória não captura todo pico em voo.
O aparelho conectado informa aproximadamente 11 GiB utilizáveis, portanto
não substitui uma validação no dispositivo de 8 GB citado no relato.

A comparação inicial das três bibliotecas não encontrou crescimento contínuo
nesses uploads. Encontrou também um custo contrário à economia residente:
no controle frio, alias BC3 atingiu cerca de 176 MiB de HWM do processo,
enquanto ASTC8 ficou perto de 58–61 MiB. É memória de processo observada durante
a preparação, não uma medição isolada do compilador ou de uma sessão de jogo.
Essa diferença permanece uma frente de otimização; a seleção por alias não
elimina todos os picos nem todos os possíveis fechamentos.

## Build e outras duas pendências

O [perfil](../../quasar/radv-integration/vendored-mesa-bc7-memory-preference-20261020/source.json)
fixa 13.045 entradas. A biblioteca foi obtida por rebuild de 121 etapas sobre
uma build Android de 877 etapas. Os quatro arquivos ACO do experimento POPS
foram restaurados antes do rebuild; a biblioteca entregue não contém esse
patch rejeitado. Os 34 shaders embarcados e os quatro exports ICD foram
verificados. Não se apresenta o rebuild incremental como uma segunda build limpa.

`VK_EXT_fragment_shader_interlock` continua desligada por padrão porque o
contrato testado não passou. A tentativa foi descartada após timeout; um
controle posterior com quatro submits vazios no driver original passou.
`VK_EXT_pageable_device_local_memory` depende de paginação/prioridade dinâmica
que o caminho SGPU publicado não demonstrou. `VK_EXT_progress_marker` não
consta no registro Khronos consultado. Ver a
[revisão de extensões](extension-contract-review-20261020.md).

O [encoder BC6H→ASTC HDR r2](bc6h-astc-hdr-r2-20261020.md) melhorou qualidade
e passou nos testes isolados, mas o candidato de descriptor HDR devolve zero.
Ele continua fora do carrier de jogos; BC6H mantém RGBA16F ou o RGB9E5
unsigned opcional. Nenhuma extensão ou opção sem implementação funcional
foi anunciada para mascarar essas pendências.
