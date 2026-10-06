# BCn → ASTC: Lee Gao, GameNative e Winlator Mali

Revisão de fontes em 2026-10-05 para o [0032 experimental](../../quasar/radv-integration/mesa-26.3-devel/bcn-astc-20261005/README.md).
Não foram instaladas bibliotecas desses projetos no launcher. A adaptação é
dentro do Quasar; funcionamento/performance em Mali não prova Xclipse 940.

## Fontes fixadas e o que realmente implementam

| Fonte / commit | Constatação no código | Uso no Quasar |
| --- | --- | --- |
| [bionic-vulkan-wrapper](https://github.com/leegao/bionic-vulkan-wrapper/tree/c8baafbd4f4835ca103acb55ec3ac13642b6b7e3) `wrapper` / `c8baafbd` | Wrapper Vulkan e BC decode; não contém o encoder ASTC pedido nessa árvore | Clonado; estudar negociação de suporte e evitar dupla emulação |
| [bcn_layer](https://github.com/leegao/bcn_layer/tree/50993a2d51772567de9c36de4d523652773f0899) / `50993a2d` | Slang decode BC → buffer RGBA → encoder ASTC 4×4 | Portar packer e AABB/projeção para GLSL; fundir com decoder RADV |
| [gamenative-wrapper](https://github.com/leegao/gamenative-wrapper/tree/b8663654f7eacad900d2a23958422c64878fdf79) `wrapper-25` / `b8663654` | ASTC 4×4/8×8 CPU; caminho GPU opt-in; BC4/5/6H permanecem descomprimidos | Alfa independente e lição de preservar estado; não copiar defaults Mali |
| [WinlatorMali](https://github.com/GunaCharanTeja/WinlatorMali/tree/fbf42d26411444249a301086da0dcb652b861b17) `bionic-mali-1.0` / `fbf42d26` | UI/launch configuram camada externa ASTC/ETC2 e cache; decoder distribuído em asset binário | Conferir variáveis e seleção do caminho; UI não é prova do algoritmo |
| [Arm astcenc 5.7.0](https://github.com/ARM-software/astc-encoder/releases/tag/5.7.0) | Decoder independente e tabelas de pesos ASTC | Oráculo host, não biblioteca de runtime do Quasar |

Os clones ficam em `Temp/quasar-external-refs`; commits, arquivos e hashes
estão no [manifest de fontes](../../data/devices/SM-S926B/2026-10-05-astc-port-31/source-manifest.json).
Não incluir a árvore inteira do Mesa nem assets binários desses launchers no Git.

## Lições concretas

**Lee bcn_layer:** `astc_encoder.slang` lê RGBA8, escolhe extremos AABB e
projeta os texels numa direção única. `astc_pack.slang` usa CEM8/CEM12 e
endpoints trit/scramble. A conversão de entrada SNORM faz remapeamento de
negativos e a de SFLOAT16 satura em 8 bits: sem correção de sampling isso
não preserva o contrato Vulkan do Quasar. Esses atalhos não foram importados.

**GameNative:** [`wrapper_bcdec.c`](https://github.com/leegao/gamenative-wrapper/blob/b8663654f7eacad900d2a23958422c64878fdf79/src/vulkan/wrapper/wrapper_bcdec.c)
usa ASTC para BC1/2/3/7, mas mantém BC4/5/6H nos formatos R8/RG8/float.
`WRAPPER_BCN_ASTC` default 1 e `WRAPPER_ASTC_BLOCK` seleciona 4×4/8×8.
O encoder RGBA usa dual-plane para alfa independente; evita que um peso RGB
determine transparência. No Quasar o mesmo cuidado vale também para R/G do BC5.

[`wrapper_device.c`](https://github.com/leegao/gamenative-wrapper/blob/b8663654f7eacad900d2a23958422c64878fdf79/src/vulkan/wrapper/wrapper_device.c)
deixa `WRAPPER_BCN_GPU` desligado: o comentário registra corrupção da tela de
início do Hades ao executar compute inline, apesar de o encoder passar isolado.
Há cap de staging e fallback CPU. Isso é evidência do próprio projeto, não
prova de que Quasar tem o mesmo bug. Nossa integração usa o save/restore meta,
flushes e drenos existentes; sua suficiência ainda precisa ser testada na GPU.

**Winlator Mali:** [`BCNConfigDialog.java`](https://github.com/GunaCharanTeja/WinlatorMali/blob/fbf42d26411444249a301086da0dcb652b861b17/app/src/main/java/com/winlator/cmod/contentdialog/BCNConfigDialog.java)
oferece ASTC/ETC2 mutuamente exclusivos, tipo compute/software e presets.
[`XServerDisplayActivity.java`](https://github.com/GunaCharanTeja/WinlatorMali/blob/fbf42d26411444249a301086da0dcb652b861b17/app/src/main/java/com/winlator/cmod/XServerDisplayActivity.java)
extrai `graphics_driver/leegao_bcn.tzst` e escreve `ENABLE_BCN_COMPUTE`,
`BCN_COMPUTE_AUTO`, `BCN_TRANSCODE_TO_ASTC`, `BCN_TRANSCODE_TO_ETC2`,
`BCN_QUALITY_PRESET` e `BCN_DISABLE_DISK_CACHE`. O preset da UI não garante
que um asset específico o respeite; o código fonte do asset não está nessa
árvore. Não confundir essas opções com flags internas do RADV.

**940 vs Mali:** JimVulkan mapeia ASTC 4×4 a T# 133/161 por observação do 920.
Não existe controle medido do 940 nesta sessão. Por isso a seleção nativa
é opt-in, restrita a dois formatos, sem promover ASTC HDR ou outros footprints.
BC4 ASTC não reduz os bytes teóricos frente a R8; BC5 e BC7 podem reduzir os
planos, mas o upload agora precisa de encode e a qualidade é lossy. Não há
dedução automática de ganho de FPS a partir de menor tamanho de textura.

## Port concluído no host, promoção não autorizada pela evidência

Compilação Android, replay 32/110, políticas/swizzles 292/292 e oráculo Arm
passaram. O corpus adversarial já mostra perda grande em BC7 single-partition.
Precisamos comparar texturas reais e sampling no 940 antes de escolher qualidade
ou defaults. BC6H/SNORM seguem no fallback correto: **port ASTC BC4–BC7 integral
não está fechado**. Não trocar HDR correto por um PASS falso.
