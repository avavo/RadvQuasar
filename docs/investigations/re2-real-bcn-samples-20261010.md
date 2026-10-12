# RE2 DX12: amostras reais de cabelo, roupa e plantas

Foram extraídas **44 texturas TEX.34 e nove definições MDF2.21** do jogo
instalado no celular, incluindo os arquivos de streaming e dos DLCs.
O jogo permaneceu fechado durante as sondas, depois do fechamento manual
pelo usuário. Os pacotes do jogo, atalhos, driver instalado e configurações
não foram modificados nesta coleta.

## O que as amostras mostram

| Arquivo/material | Formato real | Uso declarado no MDF |
| --- | --- | --- |
| `pl0070_hair_albm` | BC7 sRGB | `BaseShiftMap` |
| `pl0070_hair_nrmr` | BC7 UNORM | `NormalRoughnessMap` |
| `pl0070_hair_atos` | BC1 UNORM | `AlphaTranslucentOcclusionSSSMap` |
| `pl0005_body_albm` | BC7 sRGB | `BaseMetalMap` |
| `pl0005_body_nrmr` | BC7 UNORM | `NormalRoughnessMap` |
| `pl0005_body_atos` | BC1 UNORM | `AlphaTranslucentOcclusionSSSMap` |
| Plantas `sm10_001` e `sm10_010`: ALBM / NRMR / ATOS | BC7 sRGB / BC7 UNORM / BC1 UNORM | Base/metal / normal/roughness / alpha/translucência/oclusão/SSS |

O atlas `pl0005_body_albm` contém a roupa bege, distintivo de detetive,
calças e acessórios. O atlas `pl0004_body_albm` contém outra roupa com
colete e gravata. A semelhança do primeiro com a roupa das capturas é
uma indicação visual; ainda não houve captura dos descritores usados
na partida para comprovar a associação.

Não apareceu BC4 nestas 44 texturas. Isso não estabelece os formatos
de todos os recursos do RE2. BC2 e BC3 também não aparecem nesta seleção.

**O alpha de um ALBM de roupa não é uma máscara de opacidade:** o MDF
associa esse arquivo a `BaseMetalMap`. O cabelo associa seu ALBM a
`BaseShiftMap`. O arquivo ATOS é separado e usa os canais RGB de BC1
para os dados do material. Seu alpha BC1 é 255 nas amostras verificadas.
Portanto um teste que inspeciona apenas o canal A não testa o recorte
real desse mapa. Não foi inferido um mapeamento definitivo de todos os
canais do shader somente pelos nomes.

## Verificação na GPU

Foram selecionadas **44 combinações de textura e mipmap**, testadas em
**88 execuções** com a r7 e o Samsung, através do Wrapper antigo instalado:

- 14 combinações BC1: **Quasar e Samsung byte-idênticos** em nearest.
- 44 combinações no Quasar sem ASTC: comparação com decoder BCn
  independente sem nenhum componente com erro maior que 2/255.
  BC7 UNORM é byte-exato; BC7 sRGB admite 1/255 pela transferência de cor.
- 30 combinações BC7 convertidas para ASTC: a GPU coincide com o decoder
  ASTC independente da Arm com erro máximo de 1/255 por componente.
- Guardas de memória intactas, consultas Vulkan coerentes e contadores
  de falha de GPU sem mudança em todas as execuções concluídas.

Isso confirma a leitura isolada dos blocos originais e dos blocos ASTC.
**A conversão ASTC perde informação**, com concentração maior em mapas
de normal/roughness do que em mapas de cor. Exemplos do mipmap principal:

| Mapa de normais BC7 | Erro máximo em um componente | Pixels com algum erro >16/255 |
| --- | ---: | ---: |
| Cabelo `pl0070` | 171/255 | 355.027 de 2.097.152 (16,9%) |
| Roupa `pl0005` | 206/255 | 250.371 de 4.194.304 (6,0%) |
| Planta `sm10_001` | 191/255 | 174.644 de 1.048.576 (16,7%) |

Os seis blocos de maior erro guardados como reproduções usam modo BC7 7.
A análise de todos os blocos também encontra erros grandes no modo 4:
11.153 blocos nesse modo e 11.094 no modo 7 ultrapassam 64/255 em algum
componente. Essa comparação usa o espaço linear após sampling para
sRGB, e valores UNORM para BC7 linear; não mistura erro gamma com linear.

É um alvo concreto para melhorar o encoder ASTC. Ainda não prova que
essa perda explica a transparência da roupa ou todos os defeitos ingame,
que também foram relatados sem ASTC. O teste nearest isolado não valida
bindings, shaders, atualizações de streaming e sincronização da partida.
Não foi instalado outro driver com base apenas nesta comparação.

## Arquivos da coleta

Todos os assets completos ficam no diretório local ignorado pelo Git:

`quasar/build-re2-r7-astc-quality-20261010/`

- `re2-asset-samples/manifest.json`: 30 TEX do pacote principal/patches;
  seis nomes de DLC não encontrados nessa primeira seleção estão
  presentes na segunda extração.
- `re2-material-samples/manifest.json`: 14 TEX de DLC e nove MDF;
  inclui índices dos DLCs e prioridade dos patches.
- `re2-material-samples/material-bindings.json`: nomes, master material,
  bindings e parâmetros, sem supor que flags desconhecidas foram decifradas.
- `asset-cases.json`: 44 casos, tamanhos, mipmaps e SHA-256 dos blocos.
- `assets-device/`: 88 readbacks e logs; fonte e ASTC usam subprocessos
  separados, driver r7 final do pacote já instalado e cache de sonda isolado.
- `asset-comparison/results.json`: referências independentes e métricas.
- `asset-comparison/bc7-mode-errors.json`: erros por modo BC7.
- `asset-comparison/comparison.png`: original, ASTC e mapa de erro x4.
- `asset-comparison/repro-blocks/`: seis blocos originais de 16 bytes,
  ASTC equivalente, readbacks RGBA de 4×4 e coordenadas no atlas original.

As primeiras sondas foram interrompidas antes de produzir readback por
um arquivo TSV com finais CRLF. A execução válida usa TSV com LF e a
saída Android `quasar-re2-r7-assets-v2`; a tentativa inicial foi preservada.
O primeiro painel de thumbnails RGBA premultiplicava cores ao reduzir a
imagem; o painel de comparação válido usa RGB separado. Os bytes de
referência não foram afetados por esse painel de visualização.

## Reprodução e fontes do parser

Scripts locais: `extract-re2-texture-samples.py`,
`decode-re2-texture-samples.py`, `inspect-re2-materials.py`,
`compare-re2-asset-device.py` em `quasar/scripts/`.
O probe aceita `BCN_INPUT_BLOCKS` e `BCN_ASSET_SIZE=WxH` para a variante
`tight`; o tamanho exato do arquivo é validado antes do upload.

O extrator lê somente índice e intervalos selecionados via ADB, valida
o tamanho descomprimido, o header TEX, offsets, pitches e tamanhos dos
mips. Cada resource tem SHA-256 do payload armazenado, TEX e blocos.
Suporta o layout observado PAK 4.0 sem criptografia, com DEFLATE/ZSTD;
outros layouts são recusados.

Formato PAK/hash/compressão:
[código do REE.PAK.Tool](https://github.com/Ekey/REE.PAK.Tool).
Layouts TEX.34/MDF2.21:
[parser de SilverEzredes](https://github.com/SilverEzredes/fmt_RE_MESH-Noesis-Plugin_SILVER).
Referência BCn independente:
[texture2ddecoder / Perfare](https://github.com/K0lb3/texture2ddecoder), versão 1.0.6.
Decoder ASTC independente: Arm astcenc 5.7.0 local, `-dl` / `-ds` conforme
o formato. A codificação do host usa a mesma implementação da r7;
a decodificação de seus bytes é feita pela Arm e comparada à GPU.
