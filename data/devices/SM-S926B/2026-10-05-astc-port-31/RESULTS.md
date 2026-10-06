# BCn → ASTC: adaptação host / 0032 — 2026-10-05

Pedido: clonar/adaptar a fonte Lee Gao dentro do Quasar, pesquisar GameNative e
Winlator Mali e preparar sem ADB. **Nenhum comando GPU foi executado nesta
etapa.** Não se promete funcionamento/performance sem validação no 940.

## Resultado

**IMPLEMENTED / NOT PROVEN:** shader fundido BC decode → ASTC encode,
alocação/carrier/descriptor/view coerentes, RG e alfa independentes, bordas
parciais e flags opt-in no Xclipse 940. Default permanece geom8 e espera modo 1.
Não há Wrapper/layer externo instalado, alteração de timeouts ou pacote perf1
promovido. [Patch/arquivos](../../../../quasar/radv-integration/mesa-26.3-devel/bcn-astc-20261005/README.md).

BC4/5 UNORM + BC7 UNORM/sRGB 2D têm o caminho ASTC. BC6H unsigned/signed,
BC4/5 SNORM e 3D continuam na emulação correta. **ASTC BC4–BC7 integral ainda
não está fechado**: HDR/negativos não são saturados para RGBA8. BC1–BC3 intactos.

## Fontes e decisões

[Pesquisa pinada](../../../../docs/references/bcn-astc-transcode.md) e
[manifest](source-manifest.json): clones do Wrapper solicitado, `bcn_layer`
com o encoder real, GameNative wrapper-25 e referência de descriptors JimVulkan.
Winlator Mali UI/launch revisados no commit fixado; asset BCn binário não
recebe validação de fonte por transferência. License MIT preservada no patch
e ZIP. Nenhuma biblioteca desses projetos foi importada no launcher.

**OPEN:** T# ASTC 4×4 UNORM=133/sRGB=161 vieram da observação do 920.
O flag nativo só ativa esses formatos no 940, sem anunciar HDR ou mais footprints.
É hipótese explícita para o próximo controle, não PROVEN por compilação.

## Validação host

| Controle | Resultado e escopo |
| --- | --- |
| GLSL/SPIR-V | Sete variantes BC, incluindo `BC_OUT_ASTC`, compiladas com glslang 16.6.0 |
| Driver Android | `libvulkan_radeon.so` compilada/linkada NDK r29, AArch64/API34; sem alterar o modo seguro |
| Replay | [32 patches / 110 arquivos PASS](replay32.json), incluindo novo `bc_astc_pack.h`; delta 0032 gerado contra replay limpo 31, não duplicação do 0030/0031 |
| Política/swizzles | 292/292 casos, funções C **extraídas da fonte real**; matriz flags/tipos/formatos, fallback HDR/SNORM e todas as seleções de componentes |
| Packer vs Arm | 2048 blocos / 32768 texels, RGB/RGBA/BC4/BC5. Bitstream do próprio header GLSL em C++, decoder **Arm astcenc 5.7.0 independente**, não autoroundtrip |
| Testes focados | [70/70 PASS](focused-regression.log): BCn, defaults/pacotes, comparação/oracle, replay/navegação e regressões de prolog/VOPD |
| Sonda nativa ASTC | `vk-astc-probe` e shaders compilados; execução GPU **NOT TESTED** |
| ZIP | ELF AArch64, replay 32 e conteúdo/bytes conferidos; ASTC default desligado |

O ZIP oficial Arm foi conferido contra `release-sha256.txt`; hash no manifest.
Na primeira versão do gabarito, o peso QUANT16 era interpolado linearmente;
a tabela oficial é não uniforme. Corrigimos **o gabarito**, não o encoder nem
a tolerância para ocultar um erro. Resultados finais em [host-oracle.json](host-oracle.json).

Comparação do packer com endpoints/pesos teóricos já quantizados:

| Caso | Max delta 8-bit | Tolerância usada no teste final |
| --- | --- | --- |
| RGB | 2 | 2 |
| RGBA dual-plane | 4 | 4 |
| BC4 luminância | 1 | 1 |
| BC5 RG dual-plane | 1 | 1 |

Essas tolerâncias cobrem endpoint quantization/rounding do ASTC. **Não são**
o erro contra o BC original nem aceitação de qualidade em jogo.
Os limites RGB/RGBA foram apertados de 4/7 para 2/4 depois da correção do
gabarito de pesos; não foram ampliados para aceitar falhas.

Descoberta Python ampla: **341 testes, 74 falhas e 27 erros**; log integral em
`quasar/build-astc-host-20261005/host-regression.log`. Predominam testes de
evidência antiga/hash/fixtures e um import host, compatíveis com os problemas
históricos já registrados. Não executamos baseline integral separado nesta
rodada, portanto não declarar toda a suíte livre de regressões ou todos os
101 problemas pré-existentes por suposição. Gabaritos/hashes históricos não
foram alterados. Só o teste de contagem da série foi ajustado para verificar
o prefixo 0030/0031, preservando a fronteira e permitindo 0032 adicional.

## Qualidade: OPEN, não aprovada

Corpus separado: 512 blocos por família, metade constantes 0–255, metade
padrões adversariais (RG com oito níveis; RGB/A aleatórios). Executa também
`astc_encode_ldr` compartilhado com o shader, não só o bit packer. Todos os
blocos decodificaram; constantes tiveram erro máximo 0/0/1/3 respectivamente.

| Família | Erro máximo contra entrada 8-bit | MAE por componente |
| --- | --- | --- |
| BC4 / R | 10 | 1,539 |
| BC5 / RG independente | 37 | 8,340 |
| BC7 / RGB opaco | 161 | 18,689 |
| BC7 / RGB + alfa independente | 171 | 22,149 |

Não são blocos capturados do RDR2 nem toda a distribuição de cores BC7. Ainda
assim evidenciam perda que impede anunciar encoder rápido como solução final
de qualidade. Single-partition AABB não conserva todos os modos/partições BC7;
BC5 dual-plane aqui tem quatro níveis de peso por canal. **OPEN:** melhor
busca de endpoints/partições e qualidade em texturas reais antes de promoção.

Memória teórica original+carrier, sem alinhamento/mips: BC4≈1,5 B/texel tanto
em R8 quanto ASTC; BC5 3→2 B/texel; BC7 5→2 B/texel. BC6H≈9 continua igual.
Nenhuma medição GPU de memória/encode/sampling/FPS. Menos bytes não prova
ganho: há custo de encoder, acesso e possíveis outros gargalos no jogo.

## Artefato e continuidade

[astc1](../../../../packages/quasar940-adrenotools/astc1/README.md), ZIP em
`C:/Users/usuario/Downloads/AMD_RADV_Quasar_v0.2.5_astc1.zip` e
`quasar/build-astc-package-20261005/`; [manifest](package-manifest.json).
Não enviado ao celular, não selecionado no launcher; ADB liberado a pedido.

Quando o ADB voltar, com jogo fechado:

1. `RADV_XCLIPSE_NATIVE_ASTC=1`, transcode=0: controles Arm em `vk-astc-probe`,
   comparar primeiro Samsung/Quasar. Runner [run-astc-device.sh](../../../../quasar/scripts/run-astc-device.sh)
   para na primeira falha/timeout/incremento SGPU. Não executar grow-test.
2. Só depois do sampling nativo correto, ligar transcode e testar BC4/5/7,
   UNORM/sRGB, offsets/padding/mips/arrays/cube/swizzles/cópias e estado compute.
   Separar erro de encode lossy de erro de descriptor/upload/sampling.
3. BC6H/SNORM e BC1–BC3 precisam conservar os controles exatos; default ASTC
   desligado deve repetir regressões geom8. Não transferir os 540 PASS antigos.
4. Texturas reais/qualidade e então mesmo trecho/benchmark do RDR2; conferir
   se o Wrapper não converteu BC antes do ICD. Medir memória/frametimes/encode.

O perf1 continua **TESTED / FAIL** no relato, causa OPEN; não faz parte deste
experimento. [Logs preservados](../2026-10-05-rdr2-benchmark-geom8-perf1-30/RESULTS.md).
Pastas Quasar/ChatGPT continuam uma junction para a mesma árvore.
