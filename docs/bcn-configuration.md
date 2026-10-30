# Configuração BC4–BC7 — fonte de 30/10/2026

A base atual é Mesa 27.0.0-devel. Os padrões dependem da variante de build.
Os ZIPs RE9 anteriores continuam na base Mesa 26.3 e mantêm seus hashes;
veja o [registro](../packages/quasar940-adrenotools/re9-debug-perf-20261030/README.md).

## Variantes RE9 Debug e Perf

Ambas compilam estes padrões, dispensando repeti-los no container:

```ini
QUASAR_BC7_ASTC_ONLY=1
QUASAR_BC7_ASTC_BLOCK=12
QUASAR_BCN_COMPRESSED=2
QUASAR_BC6H_RGB9E5=1
RADV_XCLIPSE_BC5_ALIAS=1
RADV_XCLIPSE_HEAP_MB=2048
RADV_XCLIPSE_DRIVER_ID=radv
```

BC7 2D elegível guarda só ASTC 12×12, sem o original. Imagens externas, sparse,
host-transfer, storage, com vistas de bloco e imagens 1D/3D usam os respectivos
fallbacks; não se deve prometer a mesma economia para todas. BC4 usa EAC no modo
2; BC5 UNORM mantém ASTC 4×4, agora elegível para compartilhar os blocos quando
todos os layouts coincidem. RGB9E5 reduz precisão em BC6H unsigned; BC6H signed
continua RGBA16F. A conversão é com perdas e a leitura dos blocos crus pode não
reproduzir o original. O heap de 2048 MiB é um tamanho informado ao aplicativo,
não um limite físico de RAM nem proteção contra o lmkd.

Debug liga `RADV_XCLIPSE_MEM_LOG=1` por padrão e usa O2; Perf deixa esse log
desligado e usa O3. Overrides continuam válidos. Para desativar o caminho
ASTC-only numa variante RE9, defina `QUASAR_BC7_ASTC_ONLY=0`; apenas apagar
`QUASAR_BC7_ASTC_8X8` não desliga o padrão compilado.

Estas opções continuam fora do driver, no container RE9:

```ini
WRAPPER_EMULATE_BCN=0
DISABLE_BCN_COMPUTE=1
VKD3D_SHADER_CACHE_PATH=/storage/emulated/0/Games/vkd3d-re9
```

O ID RADV evita o tratamento específico de Samsung do vkd3d nesse perfil com
emulação BCn do Wrapper desligada. Outros aplicativos podem precisar de
`RADV_XCLIPSE_DRIVER_ID=auto` ou `samsung`. O cache Mesa já escolhe uma pasta
gravável do aplicativo; o caminho Windows do vkd3d permanece visível no container.
FEX, Wine e vkd3d não recebem seus padrões por macros do driver Android.

## Variante geral `default`

Mantém BC7→BC3, RGB9E5 desligado, ASTC-only desligado e ID automático conforme o
Wrapper. A tabela abaixo documenta esse perfil geral, sem overrides herdados.
Os [padrões históricos do MM Memory r2](history/bcn-configuration-r2-20261019.md)
pertencem ao ZIP e à revisão originais.

Configure as variáveis no atalho/container e encerre/reabra o jogo ao mudar.
Uma variável removida do atalho pode continuar herdada do container.
Os exemplos não habilitam logs. Sem overrides herdados, nenhuma variável extra
é necessária para o padrão BC7 → BC3.

| Textura | Padrão atual |
| --- | --- |
| BC1–BC3 | Original; decodificação nativa |
| BC4 UNORM | BC3, canal R no bloco alfa |
| BC4 SNORM | R8 SNORM |
| BC5 UNORM 2D/3D | ASTC 4×4, canais R/G de luminância/alfa |
| BC5 UNORM 1D | RG8 UNORM |
| BC5 SNORM | RG8 SNORM |
| BC6H unsigned/signed | RGBA16F |
| BC7 UNORM/sRGB | BC3 correspondente; planos compartilhados quando elegíveis |

```ini
QUASAR_BCN_COMPRESSED=1
RADV_XCLIPSE_BC7_ALIAS=1
QUASAR_BC7_ASTC_8X8=0
QUASAR_BC5_ASTC=1
QUASAR_BC5_ASTC_3D=1
QUASAR_BC6H_RGB9E5=0
```

Esses são os padrões, não uma lista obrigatória para copiar.
`RADV_XCLIPSE_BC5_ALIAS`, `RADV_XCLIPSE_BCSNORM_EXACT` e
`RADV_XCLIPSE_BC7SRGB_RGBA8` continuam com padrão `0`.

## BC7 ASTC8 opcional

```ini
QUASAR_BC7_ASTC_8X8=1
```

É suficiente para selecionar ASTC8 suportado em BC7 2D/3D. Ele tem prioridade
sobre o modo e desativa o alias BC3 mesmo se `RADV_XCLIPSE_BC7_ALIAS=1` estiver
presente. Não muda BC4 para outro formato. Imagens 1D usam o fallback BC3
sem alias enquanto essa opção está ligada; não usam ASTC nativo.
ASTC8 conserva o original separado e tem perdas de qualidade.

## Seletores

| Opção | Efeito |
| --- | --- |
| `QUASAR_BCN_COMPRESSED=0` | BC4→R8, BC5→RG8, BC6H→RGBA16F, BC7→RGBA8, antes dos overrides ASTC/RGB9E5 |
| `QUASAR_BCN_COMPRESSED=1` | Padrão: BC4 UNORM e BC7→BC3; signed BC4/BC5 expandidos |
| `QUASAR_BCN_COMPRESSED=2` | BC4 UNORM/BC7→BC3; BC4 SNORM→EAC R11 e BC5 UNORM/SNORM→EAC RG11, antes dos overrides |
| `RADV_XCLIPSE_BC7_ALIAS=0` | BC3 separado do original; não muda a seleção BC3 para RGBA8 |
| `QUASAR_BC5_ASTC=0` | BC5 UNORM usa RG8 nos modos 0/1 ou EAC RG11 no modo 2 |
| `QUASAR_BC5_ASTC_3D=0` | Desliga ASTC apenas para volumes BC5 |
| `QUASAR_BC6H_RGB9E5=1` | BC6H unsigned→RGB9E5, com perda de precisão; signed permanece RGBA16F |
| `RADV_XCLIPSE_BCSNORM_EXACT=1` | No modo 2, BC4/BC5 SNORM voltam para R8/RG8 SNORM |
| `RADV_XCLIPSE_BC7SRGB_RGBA8=1` | No modo 2 e sem ASTC8, BC7 sRGB usa RGBA8 sRGB |
| `RADV_XCLIPSE_BC5_ALIAS=1` | Compartilha EAC e BC5 UNORM→ASTC 4×4 quando todos os layouts permitem |

Para BC7 expandido, use modo 0 e ASTC8 desligado. Para desativar todos os
carriers BC4–BC7, incluindo BC5 ASTC e RGB9E5:

```ini
QUASAR_BCN_COMPRESSED=0
QUASAR_BC7_ASTC_ONLY=0
QUASAR_BC7_ASTC_8X8=0
QUASAR_BC5_ASTC=0
QUASAR_BC6H_RGB9E5=0
```

Não existe variável BC6H → ASTC HDR ativa. O
[protótipo HDR r3](investigations/bc6h-astc-hdr-r3-20261020.md) continua fora
do caminho de amostragem do jogo. RGB9E5 não ativa HDR10 de tela nem recupera
precisão perdida.

## Memória e limites

Requisitos medidos de uma imagem BC7 4096², iguais para UNORM/sRGB:

| Caminho | 1 nível | 13 níveis |
| --- | ---: | ---: |
| BC3 com alias elegível, padrão | 16 MiB | 21,375 MiB |
| Original + BC3 separado | 32 MiB | 42,75 MiB |
| Original + ASTC8 | 20 MiB | 26,75 MiB |
| Original + RGBA8 | 80 MiB | 106,75 MiB |

ASTC8 tem representação convertida menor, mas retém o original: pode usar mais
memória total que BC3 compartilhado. Alias depende de layouts compatíveis;
nem toda imagem é elegível. Com alias, uma leitura dos blocos crus pode devolver
BC3 para uma imagem declarada BC7. O caminho continua experimental e com perdas.

A conversão ocorre no upload/cópia, não em cada apresentação da tela.
Esses tamanhos não são RSS, RAM total de jogo ou picos de compilação. A
[correção de preparação](investigations/bcn-prepare-memory-20261020.md) reduz
compilação interna duplicada, mas pode alongar a primeira preparação de vários
formatos diferentes. Não comprova correção dos fechamentos relatados.

`RADV_XCLIPSE_MEMORY_RESERVE_MB=2048` é uma opção separada de orçamento, com
teto de 2048 MiB. Ela não reserva RAM física nem impede encerramento pelo Android.

Fonte: [seleção](../quasar/include/quasar_bc_format.h),
[prioridades](../mesa/src/amd/vulkan/radv_formats.c),
[padrões](../mesa/src/amd/vulkan/radv_physical_device.c),
[alias/layout](../quasar/include/quasar_bc_layout.h) e
[evidência histórica do perfil BC3](../reports/bc7-default-20261020/README.md).
