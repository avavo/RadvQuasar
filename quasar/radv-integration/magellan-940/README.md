# Perfil MAGELLAN 940 isolado

A entrega atual é [Quasar 4 Paridade](../magellan-quasar4-parity/README.md). Este perfil isolado preserva a composição MAGELLAN/formats/integrada e seus defaults próprios; não contém todos os deltas da entrega.

Base oficial Mesa 26.3.0-devel: `e1f3f372c4a661cd0e71a0cdafc4d469d56ecf35`. A série ativa aplica `quasar-magellan.patch`, `format-p01-20261012.patch`, `format-p23-20261012.patch` e `device-type-integrated-20261014.patch`; `profile.json` fixa os quatro hashes e os 126 arquivos finais. Não reaplicar 0001–0057 sobre este perfil. Os manifests anteriores permanecem em `profile-r9.json` e `profile-format-p01.json`.

A Xclipse 940 anuncia GPU integrada (`VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU`, valor 1). Essa classificação é independente da política interna de VRAM; heaps, filas e features não são modificados por esse delta. O [perfil Quasar 4 integrado](../magellan-quasar4-integrated/README.md) aplica a mesma correção sobre o Compat 9.

## Escopo e proveniência

Somente Xclipse 940 / MAGELLAN é reconhecida. Identidades SGPU desconhecidas são recusadas. Foram retirados os modelos 530/540/550/920/950/960, CHIP_TITAN, a inicialização exclusiva 530, o gate experimental Titan e o mapa legado KMAP0–2.

O mapa MGFX2 compartilhado, derivado de JimVulkan e dos offsets do kernel, permanece em `ac_mgfx2_kmap.h` com o copyright/licença originais. Um helper Quasar menor, `ac_mgfx2_regmap.h`, substitui o antigo regmap e o scaffold Magellan vazio. 49.152 offsets e 1.024 decisões de supressão são idênticos ao default anterior. Estado inicial 940 preservado; o perfil físico já validado continua baseado em VANGOGH. Mesa/ACO/SGPU compartilhados permanecem porque são necessários à 940.

Não é uma reescrita completa de Mesa nem uma troca cosmética de autoria. Histórico preservado para bisseção, com licenças. [Estrutura](../../../docs/repository-layout.md).

## Compilação, cache e memória

Os helpers próprios `radv_magellan_compile.h` e `radv_magellan_budget.h` estão incorporados no patch e mantidos aqui para seus testes diretos. ACO tem gate de até três compilações simultâneas na classe até 9 GiB físicos e quatro acima, mantendo CPUs disponíveis quando há poucos cores. Não altera os passes de otimização ou o ISA produzido. Profiling CPU por decode/submit fica desligado por padrão.

MemAvailable passa a ser um pool compartilhado entre todos os heaps, com reserva de 1 GiB na classe de 8 GB e 512 MiB acima. Consulta cacheada por 500 ms e protegida por mutex; zero disponível continua sendo zero. Tamanhos dos heaps e pisos das alocações existentes preservados. Budget é informação para o aplicativo, não teto rígido de memória. Pipeline cache interno já usa referências fracas; o cache persistente é mantido.

| Controle opcional | Default |
| --- | --- |
| RADV_XCLIPSE_COMPILE_JOBS | 3 ou 4 conforme RAM; 0 desliga gate |
| RADV_XCLIPSE_MEMORY_RESERVE_MB | 1024 ou 512 conforme RAM |
| RADV_XCLIPSE_CPU_PROFILE | desligado; 1 liga diagnóstico |

Esses controles não invalidam a identidade do shader cache. Nenhum deles é necessário para usar o perfil.

## BCn e Wrapper

BC1–BC3 ficam nativos. BC4 fica R8 exato; ASTC 4×4 não reduz seu storage amostrado e pode degradar máscaras. BC5 UNORM/BC7 2D usam ASTC 4×4; signed e BC6H usam fallback, mantendo HDR. ASTC LDR não substitui BC6H HDR. ASTC 4×4 dobraria o storage amostrado de BC1, sem economizar em BC2/BC3; não foi aplicado a esses formatos nativos.

No Wrapper que emula BCn, manter `DISABLE_BCN_COMPUTE=1 WRAPPER_EMULATE_BCN=0` para evitar emulação duplicada. Não é necessário forçar BC7_ASTC ou DRIVER_ID: defaults cuidam disso. O wrapper maior fornecido exige também `WRAPPER_ASTC_8x8=0`; essa exigência externa continua. O ICD não modifica APK, wrapper ou libbcn_layer.

## Formatos P0/P1

RGB8 UNORM usa backing RGBA8 no driver, mantendo buffers de três bytes por texel e alpha amostrado igual a um. Default ligado na 940; `RADV_XCLIPSE_RGB8=0` desliga. Escopo: imagem 2D optimal, uma amostra, flags de criação zero, sampled/transfer/host transfer. Arrays e mips passaram. Sem storage, attachment, blit, imagens externas/AHB, mutable, sparse ou cube-compatible. Esse fallback não se aplica a RGB sRGB, SNORM ou BGR.

P0 condiciona COPY_IMAGE_INDIRECT_DST à capacidade TRANSFER_DST e corrige a divergência CPU/GPU nas imagens privadas de cor com HOST_TRANSFER usando backing linear. `optimalDeviceAccess` informa esse custo; imagens comuns RGB8 continuam tiled. Nenhuma capacidade de storage foi adicionada a depth/stencil.

## Formatos P2/P3

P010 AHB é mapeado para o formato Vulkan de dois planos de 10 bits. O parser valida offsets/strides/tamanhos dos dois planos no mesmo fd e o import recusa layouts não reconhecidos. Escopo validado: buffers Samsung P010 com acesso CPU, 16×8 até 1920×1080, import nativo e external format, nearest. P010 sem flags de acesso CPU é recusado; YUV420 Samsung com planos em fds distintos continua sem import. Propriedades AHB agora propagam erros em vez de devolver propriedades vazias com sucesso.

Filtragem linear foi retirada de R10X6, R12X4 e dos dois formatos YCbCr 420 de dois planos com 10/12 bits, após erros reproduzidos com padrões variáveis. Nearest e transferências permanecem. Não inferir suporte a decode Vulkan Video, HDR de apresentação, AHB de 12 bits ou todos os layouts de câmera/codec.

PVRTC permanece sem flags de imagem/extensão. O conversor separado `pvrtc-decode` demonstrou PVRTC1 → RGBA8/sRGB por software; não integra o ICD e não oferece PVRTC2.

[Build](../../BUILDING.md) · [P2/P3: evidências e limites](../../../docs/investigations/format-p23-20261012.md) · [P0/P1](../../../docs/investigations/format-p01-20261012.md) · [Revisão r9](../../../docs/investigations/magellan-review-20261011.md) · [GPUinfo anterior](https://vulkan.gpuinfo.org/displayreport.php?id=52457)
