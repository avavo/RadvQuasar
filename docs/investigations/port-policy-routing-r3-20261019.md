# Terceira rodada das políticas do port — 19/10/2026

Historical round; the working source continues in [r4](port-policy-platform-r4-20261019.md).

Esta rodada continua a [segunda revisão](port-policy-integration-r2-20261019.md)
e reduz as coincidências contextuais de **155 em 40 arquivos para 102 em 33**.
O histórico completo do comparador é 190 → 180 → 155 → 102. Esses números não
medem autoria exclusiva ou porcentagem do binário.

## Mudanças

| Área | Resultado |
| --- | --- |
| Header Android sync | `sync/sync.h` encaminha para o header canônico `android/sync.h`, anteriormente idêntico. As declarações e os avisos Google/Apache permanecem no arquivo original. |
| Dependências | Includes Android de propriedades/log sem uso foram retirados de quatro arquivos. `ac_cmdbuf.c` também deixa de incluir `stdlib.h`, sem consumidores nesse arquivo. |
| Decodificação | `radv_format_decoder` fornece a mesma seleção ASTC/BC/ETC para a classificação de emulação, o formato dos planos e as cópias entre imagens. A finalização de uploads BC usa essa seleção; as condições de alias, barreiras e regiões permanecem iguais. |
| Descritores | Um loop emite o descritor sampled e depois o storage para cada plano. Swizzles, flags de compressão, índices e slices 3D preservam os argumentos anteriores. |
| Registradores GS | A política Quasar escolhe o endereço e o espaço uconfig/context conforme geração e nível do remapeamento, preservando valores, tracking e override do primitivo. |

Das 53 coincidências a menos, **33** vêm do header duplicado, **12** de
dependências sem uso e **cinco** de texto de implementação substituído.
Outras **três** continuam presentes no arquivo, mas saem do contexto contado.
A remoção da cópia Google não é apresentada como remoção de um algoritmo Jim.

## Validação no host

`test-port-routing.py` extrai as funções/blocos reais anteriores e atuais.
As tabelas BC e os helpers ASTC/ETC usados no teste são os do fonte; a
classificação de layout usa um fixture dos nomes VkFormat, e dependências
externas são simuladas. Passam:

- 817.920 decisões de formato em três modos BCn e combinações de capacidades;
- 7.361.289 seleções de plano, incluindo o caminho original, backing RGB/PVRTC
  e os alvos convertidos;
- 8.520 sequências de callbacks de decode/finalização, com as combinações de
  alias de origem/destino/carrier;
- 896 sequências de descritores e 28.672 sequências de registradores GS.

O header sync passa em C e C++, nas duas ordens de include. A saída
pré-processada é comparada removendo somente linhas vazias e espaços nas
extremidades; as atribuições de ponteiros para `sync_wait`/`sync_merge` também
passam pela verificação de tipos do NDK. O conteúdo do header canônico foi
comparado à cópia anterior e mantém seus avisos originais.

As suítes anteriores de clear/PM4, contrato da plataforma e integração
Android/cache/BO também passam. O perfil novo verifica 13.025 inputs.

## Build e validação nativa

A build Android passou em 874 etapas, com quatro jobs. A biblioteca stripped
tem 18.148.808 bytes e SHA-256
`0ad8b3f6578b9290b7f346ef5614e93ecdab6fc7e8ce748e0dc9c865102b5692`.
O perfil foi verificado novamente após a compilação. A comparação nativa usa
como pai o binário da segunda rodada, SHA-256
`5da3f1fc529c286c5dbc7a6d0056e0258494b40dad03936d64fb4d7595a593e8`.

No SM-S926B/Xclipse 940 conectado por Wi-Fi, passaram 21 controles:
clear completo/parcial, frontface, compute, imagens, features/capacidades,
UUID e gravação padrão do cache, importação DMA e rasterização com geometria.
Os 20 casos de raster de cada versão passam. Permanecem idênticas as 317
linhas consultadas de capacidades, os 153 valores do dump de features e o UUID
do cache.

Também foram executados **28 pares BCn**, em 56 processos, com readbacks
idênticos byte a byte e o mesmo status na comparação CPU. São BC4/BC5/BC6H
unsigned/BC7 em modos 0, 1 e 2, com uploads tight e cópias entre imagens;
BC4/BC5/BC6H signed e BC7 sRGB também são comparados em modo 1/tight.
BC5 ASTC fica ligado nos três modos; RGB9E5 e alias compartilhado BC7 ficam
desligados nessa matriz nativa. As condições de alias são adicionalmente
comparadas no teste de callbacks no host.

Os resultados CPU são preservados separadamente: **32 processos passam e 24
falham** nessa referência, com os mesmos pixels/desvios nas duas versões.
Isso confirma equivalência nesses casos; não aprova a qualidade dos encoders
nem corrige as perdas já existentes. Os arquivos de pixels integrais ficam
locais, com hashes e tamanho registrados no relatório público.

Os seis contadores de falha GPU permaneceram em zero durante as duas fases.
A GPU variou de 36 a 61 °C e a bateria de 33,9 a 35,0 °C; o runner registra
temperaturas sem limite automático de pausa. Não altera controles térmicos
Android. O Winlator estava em segundo plano, sem processo de jogo ou atividade
de display; nenhuma aplicação foi fechada para executar as sondas.

[Build, resultados, distinção das remoções e logs](../../reports/audits/quasar-port-policy-r3-20261019/README.md).
Não foram medidos FPS em jogos, RAM sob pressão, latência de cache hit ou CTS
completo. A importação nativa cobre DMA-BUF; não há teste novo dedicado de
importação por ponteiro nesta rodada.

## Reprodução

Use o [perfil da terceira rodada](../../quasar/radv-integration/vendored-mesa-port-policy-r3-20261019/source.json)
com o [guia de compilação](../../quasar/BUILDING.md).
`prepare-port-routing.py` cria um perfil novo e recusa sobrescrever o anterior.

```powershell
python quasar/scripts/test-port-routing.py `
  --baseline CAMINHO_DO_SNAPSHOT_R2 `
  --zig C:/tools/zig/zig.exe `
  --ndk C:/tools/android-ndk-r29 `
  --mesa-build CAMINHO_DA_BUILD_MESA `
  --output NOVA_SAIDA
```

O snapshot mantém os caminhos desde a raiz dos arquivos Mesa comparados.
Os hashes de todas as entradas estão no relatório do teste. As condições e
limites de alias parcial e perdas dos encoders BCn permanecem os da revisão
MM Memory r2; esta mudança não altera defaults nem qualidade dos encoders.
