# RE2: contornos para BC4–BC7 e pressão de RAM

Pesquisa em 2026-10-09. Escopo: avaliar caminhos; sem instalar camada,
reintegrar patches ou executar o jogo. Base: extensions250-r1/0045 e a
camada 0003 já preparada.

**Atualização posterior:** o usuário priorizou a abertura DX12 e exigiu
correções distribuíveis pelo driver. A pesquisa abaixo registra alternativas,
sem constituir autorização atual para substituir a camada do Winlator.
O [0046/r2 e os ajustes de FEX](../../data/devices/SM-S926B/2026-10-09-re2-dx12-39/RESULTS.md)
permitiram abrir DX12 com a camada original; a validação visual continua pendente.

## Recomendação

Primeiro testar a 0003 no RE2 com orçamento de texturas baixo. Depois reduzir
a representação de BC4/BC5 para R8/RG8, mantendo a decodificação correta.
ASTC 4×4 é uma segunda etapa para BC7, condicionada a qualidade, sRGB e pico
de memória. Preservar o ID Samsung e o caminho nativo BC1–BC3.

A arquitetura proposta é híbrida:

| Formato do jogo | Representação recomendada | Situação |
| --- | --- | --- |
| BC1–BC3 | Blocos nativos | Já validados contra Samsung |
| BC4 UNORM/SNORM | R8 UNORM/SNORM | Cabe em 1 byte/texel, sem recodificação com perda |
| BC5 UNORM/SNORM | RG8 UNORM/SNORM | Cabe em 2 bytes/texel, sem recodificação com perda |
| BC7 UNORM/sRGB | RGBA8 correto; ASTC 4×4 opcional | ASTC economiza memória, exige encoder melhor e controles |
| BC6H unsigned/signed | RGBA16F correto | Preservar HDR e negativos; ASTC HDR não validado no 940 |

R8/RG8 já existem na emulação interna 0030, mas ainda precisam ser adaptados
à camada externa 0003. Não basta mudar o enum do formato: ajustar escrita do
decoder, tamanhos/strides dos buffers, views, canais ausentes, cópias e SNORM.
O [GameNative wrapper, fonte fixada](https://github.com/leegao/gamenative-wrapper/blob/b8663654f7eacad900d2a23958422c64878fdf79/src/vulkan/wrapper/wrapper_bcdec.c)
também usa R8/RG8 para BC4/BC5 e reserva ASTC para os formatos de cor.

## O que as evidências locais já permitem afirmar

- [RE2/0045/0003](../../data/devices/SM-S926B/2026-10-09-re2-bc7-srv-38/RESULTS.md):
  SRV resolvida; camada antiga corrompe upload copy2 e sRGB; LMK encerrou o
  Winlator. A 0003 passou as sondas, mas o jogo com ela continua NOT TESTED.
- [ASTC no 940](../../data/devices/SM-S926B/2026-10-05-astc-device-32/RESULTS.md):
  sampling ASTC 4×4 UNORM 2D passou 4/4 controles contra Arm. Transcode
  BC4/BC5/BC7 executou sem novos contadores SGPU. sRGB e combinações abertas.
- O encoder experimental apresentou erro máximo 9/255 em BC4, 34/255 em
  BC5 e 161/255 em BC7 no corpus adversarial do aparelho. Isso aponta perda
  do encoder, não ausência de ASTC no hardware; não mede texturas reais do RE2.
- [0030/0031](../../data/devices/SM-S926B/2026-10-05-bcn-0030-28/RESULTS.md):
  decodificação interna correta passou 540 casos, incluindo BC1–BC3 nativos.
  Esses patches estão fora do perfil atual e seus PASS não validam o RE2.
- O log do RE2 anuncia heap DEVICE_LOCAL de 8 GiB. Esse número não representa
  RAM exclusivamente disponível ao jogo; o fechamento foi por pressão real
  de memória do Android.

## Quanto pode economizar

Estimativas de payload da imagem substituta, sem BC original, staging,
alinhamento, mips ou outras alocações. Não são medições de RSS/PSS.

| Conversão | Atual na 0003 | Proposta | Redução do payload |
| --- | ---: | ---: | ---: |
| BC4 → R8 | 4 B/texel | 1 B/texel | 75% |
| BC5 → RG8 | 4 B/texel | 2 B/texel | 50% |
| BC7 → ASTC 4×4 | 4 B/texel | 1 B/texel | 75% |
| BC6H → RGBA16F | 8 B/texel | 8 B/texel | Nenhuma nesta proposta |

ASTC usa blocos de 16 bytes; 4×4 resulta em 1 byte/texel.
[Formato ASTC, Arm](https://github.com/ARM-software/astc-encoder/blob/main/Docs/FormatOverview.md).
Uma textura 4096×4096 RGBA8 ocupa 64 MiB no nível base; ASTC 4×4 ocupa 16 MiB.
Com cadeia completa de mips, aproximadamente 85,3 contra 21,3 MiB.
BC4 em R8 já ocupa o mesmo payload do ASTC 4×4; recodificá-lo não traz
economia adicional e introduz perda.

Na integração interna 0032, o BC original permanece para cópias/readback:
BC7 original+RGBA8 ≈5 B/texel, original+ASTC ≈2 B/texel, economia teórica de
60% nesses dois planos. Não confundir esse caso com os 75% do payload isolado.

## Por que a flag ASTC não basta

O HEAD remoto de `leegao/bcn_layer` consultado por `git ls-remote` permanece
`50993a2d51772567de9c36de4d523652773f0899`, o mesmo estudado em 05/10.
A camada instalada antiga e a base 20a3411+0001+0002+0003 não incorporam esse
caminho ASTC. Uma variável de ambiente não adiciona o encoder ao binário.

Na [fonte upstream fixada](https://github.com/leegao/bcn_layer/blob/50993a2d51772567de9c36de4d523652773f0899/src/bcn_layer.cpp),
`BCN_TRANSCODE_TO_ASTC=1` é recusado quando `textureCompressionASTC_LDR`
está falso. O encoder também verifica capacidades de inteiros de 8/16 bits.
O suporte nativo parcial do 0032 não equivale ao feature ASTC LDR completo:
o [contrato Vulkan](https://docs.vulkan.org/refpages/latest/refpages/source/VkPhysicalDeviceFeatures.html)
exige todos os footprints LDR UNORM/sRGB para anunciar esse feature.

Um port restrito a 4×4 deve consultar os formatos realmente usados, suas
capacidades e `ImageFormatProperties`, com fallback correto. Não promover
suporte completo a partir do controle 4×4 UNORM. O extensions250-r1 atual
também não contém o port nativo ASTC do 0032.

## Qualidade e pico de RAM

O [encoder upstream](https://github.com/leegao/bcn_layer/blob/50993a2d51772567de9c36de4d523652773f0899/src/astc_encoder.slang)
usa extremos AABB e um bloco de uma partição. O 0032 corrigiu independência
de alfa/canais e bordas, mas a qualidade BC7 adversarial segue insuficiente.
ASTC suporta partições e pesos independentes; é necessário explorar melhor
essas opções, medir erro em texturas reais e avaliar máscaras/alfa.

A [implementação da camada](https://github.com/leegao/bcn_layer/blob/50993a2d51772567de9c36de4d523652773f0899/src/bcn.cpp)
materializa um buffer RGBA antes do encode. O destino final menor não garante
pico menor durante o carregamento. Proposta: decode+encode por bloco na mesma
invocação, ou lotes com limite de staging e liberação após fence, sem esperar
a fila inteira a cada textura. O 0032 já tem a primeira arquitetura, porém
sua reintegração ao perfil atual precisa de revisão e regressão.

Manter BC7 sRGB em ASTC sRGB e as views mutáveis UNORM/sRGB. O sampling sRGB
nativo ainda está NOT TESTED no 940. A conversão sRGB deve ocorrer com a
semântica correta de filtragem. BC6H não deve ser achatado para UNORM8;
SNORM não deve perder valores negativos.

## Outras rotas

| Rota | Avaliação para esta sessão |
| --- | --- |
| 0003 + textura baixa no jogo | Menor alteração para verificar aparência e medir o kill; não elimina expansão |
| R8/RG8 na camada 0003 | Primeira otimização recomendada: menor payload sem novo erro de compressão |
| BC7 → ASTC 4×4 | Melhor candidato de compressão já parcialmente demonstrado no 940 |
| BC7 → ETC2 RGBA | Upstream tem encoder; mesmo payload de ASTC 4×4, também com perda; controle nativo/qualidade específico ainda necessário |
| BC7 → BC3 | Já apresentou erro 163/255 na emulação antiga; não reutilizar como correção geral |
| ASTC 6×6/8×8 | Menos bytes, mas footprints não validados nesta sessão e qualidade mais difícil; começar por 4×4 |
| Cache ASTC em disco | Pode poupar trabalho em cargas repetidas; não remove o payload residente necessário |
| Trocar DXVK por versão legacy | Pode evitar copy2, mas mantém o problema de cor/RAM da camada antiga; fraco como solução principal |
| Basis/UASTC | Não é substituição direta dos blocos BC7 existentes; requer preparar/reencodar os assets ou uma conversão adicional |

## Emulação interna sem usar ID Turnip

Existe uma alternativa à troca de identidade: reintegrar 0030/0031 num
perfil experimental, manter ID Samsung e selecionar explicitamente uma
única emulação BC4–BC7. Para o caminho interno, desativar a camada externa
e a emulação do Wrapper. Isso depende de um pacote que contenha realmente
os patches e de validar as consultas e o encaminhamento no launcher.
Desativar esses componentes no extensions250-r1 atual deixaria BC4–BC7
sem decoder. Não é um preset pronto para aplicar ao pacote atual.

Para uma camada externa otimizada, manter a negociação atual que passou no
0045 e verificar o formato final recebido pelo ICD. Não ativar também a
emulação interna. O objetivo é que o componente responsável pela imagem
tenha um único contrato coerente de formato, alocação, upload e cópia.

## Próxima sequência de validação

1. 0003 + extensions250-r1, texturas baixas: título, primeira cutscene e
   trecho jogável; capturar logs de cópias descartadas e pico de memória.
   A 0003 descarta alguns tipos de cópia/readback; PASS das sondas não prova
   que o jogo não os usa.
2. Inventariar bytes/alocações por BC4, BC5, BC6H e BC7 e separar payload
   residente de temporários. Isso define onde a otimização terá impacto.
3. Candidato R8/RG8: comparar com a 0003 em copy legacy/core/KHR, offsets,
   padding, mips/arrays, swizzles, cópias e SNORM; então repetir o RE2.
4. BC7 ASTC opt-in: primeiro sRGB/UNORM nativo, depois encoder e texturas
   reais, mips/arrays/cópias e restauração do estado compute; medir pico,
   estabilidade e tempo de upload. Ganho de FPS continua hipótese separada.

Como contorno adicional, `dxgi.maxDeviceMemory` pode reduzir a memória
reportada ao RE2. O [DXVK 2.7.1](https://github.com/doitsujin/dxvk/blob/v2.7.1/dxvk.conf)
esclarece que essa opção não é um limite rígido de alocação e o jogo pode
ignorá-la. Preferir baixar o orçamento de texturas no próprio jogo e medir.

Resultado desta pesquisa: ASTC é tecnicamente possível, mas o caminho mais
curto é 0003 → R8/RG8 → BC7 ASTC com qualidade validada. Nenhuma dessas
otimizações recebeu validação nova de RE2 nesta pesquisa.
