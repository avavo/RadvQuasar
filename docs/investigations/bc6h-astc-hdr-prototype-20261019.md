# BC6H → ASTC HDR: encoder e limite de amostragem — 19/10/2026

O encoder ASTC HDR foi implementado e executado no Xclipse 940 em compute.
Os blocos produzidos coincidem com o host e são decodificados pelo Arm
astcenc. **Ainda não é uma opção de textura para jogos:** stock e Quasar
reportam o recurso HDR desativado e nenhum suporte de amostragem aos formatos
ASTC HDR consultados. A qualidade do encoder simples também permanece aberta.

## Código implementado

O [header compartilhado C++/GLSL](../../quasar/include/quasar_astc_hdr.h)
recebe dezesseis texels RGB em bits FP16, com dimensão válida de 1×1 a 4×4.
Preserva bordas parciais repetindo o último texel válido. Rejeita dimensões
inválidas, valores negativos, infinitos e NaNs; não satura esses valores em LDR.

O encoder usa a representação pseudo-logarítmica HDR especificada pelo ASTC,
um bloco 4×4 de 128 bits, modo de endpoints **CEM11 direto** e oito pesos por
texel em um único plano. A seleção procura dois extremos no espaço HDR e
escolhe os pesos por erro quadrático nesse espaço. Cores constantes usam
void-extent HDR e guardam os bits FP16 exatos, incluindo zero e subnormais.
Não converte primeiro as cores para RGB8.

Esta primeira implementação cobre a alternativa direta do CEM11: oito bits
para cada endpoint R/G e sete para B. Ainda não procura endpoints diferenciais,
múltiplas partições ou modos com mais pesos. Essas restrições explicam parte
das perdas e devem ser tratadas antes de um caminho geral.

O [shader de teste](../../quasar/shaders/quasar_bc6_astc_hdr_test.comp) usa o
decoder BC6H do Quasar e o encoder novo em buffers. Registra por bloco se a
entrada foi aceita. Há teste de BC6H unsigned e signed, mas **o signed não foi
integrado ao driver**: aceitar um bloco sem negativos não resolve uma imagem
signed inteira com blocos negativos. O caminho signed continua RGBA16F.

As regras de formato vêm da [especificação ASTC da Khronos](https://github.com/KhronosGroup/DataFormat/blob/main/astc.txt),
especialmente CEM11, aplicação de pesos HDR e void-extent. O helper de escrita
de bits existente mantém o crédito MIT de Lee Gao. O decoder independente
usado nos testes é [Arm astcenc 5.7.0](https://github.com/ARM-software/astc-encoder/releases/tag/5.7.0).

## Validação no host

O [teste reproduzível](../../quasar/scripts/test-bc6-astc-hdr.py) compila o
mesmo header usado pelo shader e aprova:

- **34.304 blocos ASTC HDR**, com a saída FP16 da Arm idêntica ao modelo local
  do bitstream. O modelo serve à comparação; o decoder Arm é independente.
- **31.744 blocos constantes exatos**, percorrendo todos os padrões FP16
  finitos com bit de sinal zero nos três canais, com permutações por canal.
  A saída chega a **65.504**, sem limitação a 1,0.
- Todos esses 31.744 padrões também passam no round trip FP16/pseudo-log HDR.
- **33.792 padrões negativos ou não finitos rejeitados**; a saída é limpa
  e o chamador recebe `false`.
- Gradientes, intervalos estreitos, ruído, os quatorze modos BC6H válidos
  e todas as dezesseis dimensões parciais. O decoder Quasar é comparado com
  o decoder BPTC do Mesa usando conversão IEEE `_Float16` do compilador.
- SPIR-V do shader validado pelo `glslangValidator --spirv-val`.

O decoder Arm escreve EXR HALF, lido pelo
[leitor de transporte de teste](../../quasar/scripts/astc-hdr-exr.py).
O leitor aceita scanlines HALF/FLOAT com compressão NONE/ZIPS/ZIP; não é
um leitor EXR de uso geral. O layout e o algoritmo ZIP são descritos na
[documentação OpenEXR](https://openexr.com/en/latest/OpenEXRFileLayout.html).

| Corpus | Blocos | RMS do erro em stops |
| --- | ---: | ---: |
| Constantes | 31.744 | 0 |
| Gradientes | 512 | 0,0840 |
| Intervalos estreitos | 512 | 0,0317 |
| Ruído HDR | 512 | 7,4444 |
| Modos BC6H válidos com bits aleatórios | 512 | 1,4787 |
| Bordas parciais | 512 | 0,0600 |

A métrica é a raiz da média de
`log2((decodificado + 2^-24)/(original + 2^-24))²` nos canais RGB.
Os corpora aleatórios são adversariais e não representam texturas de jogos.
Os erros elevados mostram que validade do bitstream não certifica qualidade
adequada. Não há afirmação de equivalência visual com RGBA16F ou RGB9E5.

## Execução no celular

O [runner](../../quasar/scripts/run-bc6-astc-hdr-device.py) registra:

- **3.585 casos GPU** com saída e status byte a byte iguais ao host,
  incluindo os quatorze modos BC6H, signed/unsigned e bordas parciais.
  O caso extra exercita threads além da contagem no último workgroup.
- Nenhuma violação dos bytes de guarda. As seis contagens de falha ficam
  iguais antes/depois; GHG/GTO já estavam em 29 no início, não em zero.
- **1.961 blocos aceitos produzidos pela GPU** também decodificados pela Arm,
  com valores finitos e pico 65.504. Sete blocos repetidos completam o atlas
  e não são contados como casos novos.
- Temperaturas e bateria são registradas, sem interrupção por limiares.

Foi carregada a biblioteca otimizada anterior, SHA-256
`be9474f98cf080e0bfdc4b9dc2e134dfbf9e9df5d18168c304b9960869a1de7a`.
O shader novo é carregado pela ferramenta de compute. Isso não equivale a
uma nova biblioteca contendo o caminho de texturas integrado.

## Bloqueio para uso no driver

As consultas reais retornam `textureCompressionASTC_HDR=0` no stock
Samsung 1.3.304 e no Quasar 1.4.363. Para ASTC 4×4 SFLOAT e 8×8 SFLOAT,
ambos retornam zero em sampled image, filtro linear e transfer destination.
ASTC UNORM e RGBA16F têm suporte anunciado.

Um diagnóstico adicional colocou blocos void-extent HDR em uma imagem ASTC
LDR e recebeu a cor de erro, com 704 componentes divergentes e guardas intactas.
Esse diagnóstico **não é um teste de conformidade de amostragem HDR** e não
prova impossibilidade física do hardware; mostra que o leitor LDR atual não
é um substituto validado. O histórico também registra uma tentativa anterior
com descriptor 147 que retornou zero, [retirada antes da entrega](re2-r7-bcn-astc-20261010.md).

O caminho de amostragem HDR precisa ser identificado e validado antes de
selecionar ASTC HDR como carrier BC6H. Por isso, não há nova variável ativa,
mudança de defaults ou ZIP de driver com essa opção. Os ZIPs anteriores mantêm
seus hashes e o BC6H usa RGBA16F ou RGB9E5 unsigned conforme sua configuração.
Uma conversão de volta para RGBA16F antes de amostrar precisaria de memória
para essa representação e não demonstraria a economia pretendida.

A implementação e suas identidades estão no
[manifesto do protótipo](../../quasar/radv-integration/bc6h-astc-hdr-prototype-20261019/manifest.json).
[Evidência publicada](../../reports/bc6h-astc-hdr-20261019/README.md).

```powershell
python quasar/scripts/test-bc6-astc-hdr.py --zig <zig.exe> --astcenc <astcenc.exe> --glslang <glslangValidator.exe> --output <host-novo>
python quasar/scripts/run-bc6-astc-hdr-device.py --session <host-novo> --output <device-novo> --driver <vulkan.quasar.so> --adb <adb.exe> --serial <dispositivo> --ndk <ndk-r29> --glslang <glslangValidator.exe> --astcenc <astcenc.exe>
```
