# Configuração BC4–BC7 na Quasar v0.4.9a

A fonte usa Mesa 27.0.0-devel, commit `327149eb7eb`. Defina `QUASAR_RAM=1`
no ambiente do jogo e reinicie o processo para ativar o perfil de memória da
v0.4.9. Variável ausente ou com valor inválido usa `QUASAR_RAM=0`.

## Padrões em tempo de execução

| Opção | `QUASAR_RAM=0` (v0.4.8) | `QUASAR_RAM=1` (v0.4.9 RE9) |
| --- | --- | --- |
| BC6H unsigned/signed | RGBA16F | RGB9E5 para unsigned, RGBA16F para signed |
| BC7 UNORM/sRGB | BC3 correspondente | ASTC 12×12 em imagens 2D elegíveis, com fallback |
| `QUASAR_BC7_ASTC_ONLY` | 0 | 1 |
| `QUASAR_BC7_ASTC_BLOCK` | 8, inativo sem ASTC-only | 12 |
| `QUASAR_BC6H_RGB9E5` | 0 | 1 |
| `QUASAR_BC7_BC3` | 1 | 1 |
| `QUASAR_BCN_COMPRESSED` | 1 | 2 |
| `RADV_XCLIPSE_BC5_ALIAS` | 0 | 1 |
| `RADV_XCLIPSE_HEAP_MB` | 0, sem teto adicional | 2048, perfil específico RE9 |
| `RADV_XCLIPSE_DRIVER_ID` | auto | radv |
| `RADV_XCLIPSE_LAYERED_RADV` | 0 | 1 quando o driver expõe identidade Samsung |

BC4/BC5 mantêm os caminhos anteriores: BC4 UNORM usa BC3 no modo 1 e EAC R11
no modo 2; BC4 SNORM usa R8 SNORM no modo 1 e EAC no modo 2. BC5 UNORM
continua preferindo ASTC 4×4 quando suportado, com fallbacks por tipo de imagem;
BC5 SNORM usa RG8 SNORM no modo 1 e EAC RG11 no modo 2. O compartilhamento de
armazenamento depende dos layouts. BC1–BC3 continuam nativos.

O ZIP v0.4.9a usa O3 e mantém o log de memória desligado nos dois modos. A
[comparação dos binários anteriores](../packages/quasar940-adrenotools/re9-debug-perf-20261030/README.md)
não mostrou vantagem GPU consistente; seus resultados não validam estas builds.

Configure as opções no atalho/container, encerre e reabra o jogo para aplicar.
Overrides individuais prevalecem sobre o perfil. Para comparar os dois modos,
limpe overrides herdados da tabela antes de alternar `QUASAR_RAM`.
Para selecionar BC6H RGBA16F e BC7 RGBA8, zere `QUASAR_BC7_ASTC_ONLY`,
`QUASAR_BC7_ASTC_8X8`, `QUASAR_BC7_BC3` e `QUASAR_BC6H_RGB9E5`.

## BC7 compacto em ASTC 8×8

```ini
QUASAR_BC7_ASTC_ONLY=1
QUASAR_BC7_ASTC_BLOCK=8
```

## BC7 compacto em ASTC 12×12

```ini
QUASAR_BC7_ASTC_ONLY=1
QUASAR_BC7_ASTC_BLOCK=12
```

Em imagens BC7 2D elegíveis, ASTC-only conserva só a representação ASTC,
sem uma segunda cópia dos blocos originais. Alterar apenas `ASTC_BLOCK` não liga
ASTC. Imagens externas, sparse, host-transfer, storage e com vistas de bloco
podem usar fallback. Imagens 1D não usam ASTC nativo; o caminho 3D suportado
usa ASTC 8×8, mesmo com o seletor 12. A economia não vale para toda imagem.
As conversões têm perdas; 12×12 geralmente sacrifica mais qualidade.

A opção antiga `QUASAR_BC7_ASTC_8X8=1` também continua disponível, mas conserva
o original mais a cópia ASTC. Ela tem prioridade sobre BC3 e não equivale à dupla
ASTC-only acima. ASTC mantém a distinção UNORM/sRGB.

## BC6H unsigned em RGB9E5

```ini
QUASAR_BC6H_RGB9E5=1
```

Reduz a representação convertida de 8 para 4 bytes por pixel, com perda de
precisão e de faixa dinâmica. BC6H signed permanece RGBA16F. Não ativa HDR10
de tela nem o [protótipo BC6H→ASTC HDR](investigations/bc6h-astc-hdr-r3-20261020.md),
que continua fora do caminho de amostragem do jogo.

## Outros seletores

| Opção | Efeito |
| --- | --- |
| `QUASAR_BCN_COMPRESSED=0` | Desliga os carriers BC3/EAC do seletor geral; overrides ASTC/RGB9E5 continuam separados |
| `QUASAR_BC7_BC3=0` | Seleciona RGBA8 para BC7 quando nenhum caminho ASTC é usado |
| `RADV_XCLIPSE_BC7_ALIAS=1` | Permite compartilhar o carrier BC3, se selecionado e com layouts compatíveis |
| `QUASAR_BC5_ASTC=0` | BC5 UNORM usa RG8 nos modos 0/1 ou EAC RG11 no modo 2 |
| `QUASAR_BC5_ASTC_3D=0` | Desliga ASTC somente para volumes BC5 |
| `RADV_XCLIPSE_BCSNORM_EXACT=1` | No modo 2, BC4/5 SNORM voltam para R8/RG8 SNORM |
| `RADV_XCLIPSE_BC7SRGB_RGBA8=1` | Preserva o fallback RGBA8 sRGB quando BC3 seria selecionado, sem ultrapassar ASTC |

Para desligar todos os carriers BC4–BC7, zere também `QUASAR_BC5_ASTC`, além
de `QUASAR_BCN_COMPRESSED`, ASTC-only, ASTC8, BC7_BC3 e RGB9E5.

## Wrapper, identidade e cache

No perfil RE9 com emulação interna do driver, estas opções ficam no container:

```ini
WRAPPER_EMULATE_BCN=0
DISABLE_BCN_COMPUTE=1
QUASAR_RAM=1
VKD3D_SHADER_CACHE_PATH=/storage/emulated/0/Games/vkd3d-re9
```

O ID RADV evita o tratamento específico de Samsung do vkd3d nessa configuração.
Se usar outro caminho BCn do Wrapper, selecione `RADV_XCLIPSE_DRIVER_ID=auto`
ou `samsung` conforme necessário. O driver não altera FEX, Wine ou o ambiente
Windows do vkd3d. O cache Mesa já escolhe uma pasta gravável do aplicativo;
o caminho vkd3d permanece visível no container, por escolha do usuário.

## Memória e RDR2

O armazenamento normal exige mais memória. Uma imagem BC7 4096² de um nível
com original mais RGBA8 requer cerca de 80 MiB; o caminho histórico BC3
compartilhado elegível requer 16 MiB; original mais ASTC8, 20 MiB.
Esses requisitos não são RSS, RAM total do jogo ou economia garantida de uma sessão.

O teto `RADV_XCLIPSE_HEAP_MB=2048` do perfil RE9 só altera o heap e orçamento
informados. Não reserva RAM, não impõe um limite físico às alocações e não evita
o lmkd. **Não é um padrão universal para RDR2.** Para testar sem esse teto:

```ini
RADV_XCLIPSE_HEAP_MB=0
```

Na biblioteca v0.4.9 encontrada no SM-S926B do laboratório, a consulta sem
trabalho GPU passou de 2 GiB para 8 GiB com esse override. O usuário esclareceu
que o novo `ERR_GFX_D3D_DEFERRED_MEM` acontece em outro aparelho, cujo driver
ainda não foi identificado. A medição não diagnostica essa falha. Não significa 8 GiB
de RAM física livre. Veja a [investigação RDR2](investigations/rdr2-memory-regression-20261102.md).
`RADV_XCLIPSE_MEMORY_RESERVE_MB` é um ajuste separado de orçamento, com teto
2048 MiB; também não reserva RAM física.

Fontes: [prioridades](../mesa/src/amd/vulkan/radv_formats.c),
[padrões/heap](../mesa/src/amd/vulkan/radv_physical_device.c),
[política BCn](../quasar/include/quasar_bc_format.h),
[layout](../quasar/include/quasar_bc_layout.h) e
[validação atual](investigations/repository-refresh-20261102.md).
