# Quasar 0.4.5, BCN R4 e RE4: fechamento de 18/10/2026

Registro consolidado de 17–18/10/2026, no fuso America/Sao_Paulo. O trabalho
BC4–BC7 está concluído no pacote R4, com suas escolhas e limites documentados.
O último ZIP entregue é **Quasar-v0.4.5-R4-RE4-Auto**, que acrescenta a
automatização do cache do RE4 à mesma base de renderização R4.

## Pacotes e identidades

| Pacote | SHA-256 da biblioteca | Escopo |
| --- | --- | --- |
| [0.4.5](../../packages/quasar940-adrenotools/quasar4-v045-20261017/README.md) | `567e1ec60781aa8fb946c73397fe7b0ea6787ca5096c61853bcb9e70d2a94fcb` | Correções VM/frente-verso herdadas, POPS desligado, unroll parcial 8, controles nativos focados |
| [BCN R3](bcn-round3-20261017.md) | `3071611650e03e74d2a3a34992310273283850f1f536b438c1fffedff26afb0b` | BC4 por colunas; pesquisa BC7 ASTC mantida fora do caminho padrão |
| [BCN R4](bcn-r4-20261017.md) | `09736ef61df8b97b430e9353b3c2c019e2a37d303c3783f1059f3076c5a7463b` | Fechamento BC4–BC7; 118 processos, sem incremento dos contadores GPU |
| R4 REEngine | `0e1fc1ae4ba8a2ba40117f0517c53b6e2383f87c873e25b82529ea8598f8869f` | Marcador FUSE automático para RE Engine |
| [R4 RE4 Auto](../../packages/quasar940-adrenotools/quasar4-r4-re4-auto-20261018/README.md) | `be87bc68b1d47a0bf3510021d57161fdb3bd458b247392f4d54701bb861f9529` | Cache Mesa 2 GiB automático para `re4.exe`; 12 controles nativos aprovados |

ZIP RE4 Auto: 4.538.006 bytes, SHA-256
`542eb02f7e6eb1bc4a76a33bef8968dc53e1185e32a43ba75a55520fd0e546e1`.
O arquivo foi copiado para Download no PC e no celular, com hash conferido.
Isso não comprova que o usuário já o selecionou no Winlator.

## BC4–BC7: trabalho concluído

As representações finais do R4 são:

| Entrada | Representação convertida padrão | Alternativa |
| --- | --- | --- |
| BC4 UNORM | BC3, aproveitando o bloco BC4 no alfa | `QUASAR_BCN_COMPRESSED=0`: R8 exato |
| BC4 SNORM | R8 | Decoder por colunas com quatro lanes |
| BC5 UNORM 2D | ASTC 4×4 luminância/alfa, encoder fast8 | `QUASAR_BC5_ASTC=0`: RG8 exato |
| BC5 SNORM ou 3D | RG8 | Sem conversão ASTC |
| BC6H unsigned/signed | RGBA16F, decoder compilado com `glslang -O` | `QUASAR_BC6H_RGB9E5=1`: RGB9E5 somente unsigned |
| BC7 linear/sRGB | RGBA8 | Candidatos ASTC ficaram como pesquisa |

No controle final, BC4→BC3 tem erro máximo de dois níveis. BC5 ASTC teve
erro máximo R/G de 18 níveis e pior média de canal 9,4504 nos padrões
aleatórios; B/alfa e composição do swizzle passaram exatos. Esses limites
fazem parte do fechamento, sem transformar os carriers em codecs sem perdas.

O BC5 4096² com um nível passou de 48 para 32 MiB de alocação pedida pelo
driver, retendo o original. Com 13 níveis, 64,1 para 42,8 MiB. A preparação
BC5 sem cache caiu de aproximadamente 334 para 71–81 ms; o upload preparado
512² ainda custa 0,292 ms contra 0,134 ms do caminho RG8. Para BC6H unsigned,
o upload preparado caiu de 0,648 para 0,500 ms; a primeira preparação sem
cache ficou perto de 821 ms. Custos de preparação e de conversão GPU não
devem ser misturados.

O split BC6H RG16F + R16F preservou os resultados nos protótipos e reduz a
representação convertida 4K de 128 para 96 MiB. Não foi integrado: precisaria
de um segundo descritor e de duas leituras nos shaders reais. RGB9E5 está
disponível como opção e perde precisão de canais pequenos quando outro canal
é muito maior. Nenhuma dessas escolhas habilita HDR10 do painel por si só.

O BC7 ASTC teve melhorias experimentais no encoder, mas continuou muito mais
lento e com perdas relevantes, inclusive alfa. O caminho padrão permaneceu
RGBA8. Quatro lanes por bloco não melhoraram os decoders BC6H/BC7 no upload
real do driver; essa alternativa foi rejeitada. As escolhas finais já estão
concluídas, sem necessidade de repetir a rodada para este registro.

Relatórios preservados: [opções iniciais](bcn-options-20261017.md),
[armazenamento](bcn-storage-prototypes-20261017.md),
[follow-up](bcn-followup-20261017.md), [rodada 2](bcn-round2-20261017.md),
[rodada 3](bcn-round3-20261017.md) e [fechamento R4](bcn-r4-20261017.md).

## RE4: abertura, armazenamento e desempenho

O [registro detalhado](re4-startup-performance-20261018.md) distingue falhas
do Wrapper, configuração herdada, armazenamento e pressão de memória.

- O Wrapper foi corrigido para preservar as capacidades de subgrupo e usar
  bibliotecas Android reais, com pré-carregamento ADPF antes do namespace
  AdrenoTools. Wrapper estável: `4a8d3f760d29dbe41504c5675be4e7281c3b095e0bc79778f0c928475477dcfd`.
  O perfil usado ao final é VKD3D **3.0.1 ARM64EC**.
- O Winlator combina variáveis do container e do atalho. Um novo atalho
  criado no gerenciador herdava VKD3D 2.8 e `VKD3D_SHADER_MODEL=6_6` do
  container, enquanto o outro usava 3.0.1. Os atalhos foram sincronizados.
  O usuário resolveu a falha de abertura mais recente retirando o shader
  level; depois foi confirmada a ausência de `VKD3D_SHADER_MODEL` também no
  container. Não foi concluído um teste de aberturas repetidas.
- Verificações de arquivos inexistentes sobre Android FUSE provocavam
  varreduras repetidas pelo Wine. O marcador vazio `natives/STM/.ciopfs`
  elevou uma mesma fase de 6,4 para 14,5 FPS. O driver cria esse marcador
  uma vez por processo, apenas com `re_chunk_000.pak` ao lado do executável
  e diretório em FUSE; `QUASAR_REENGINE_FUSE_FIX=0` desliga a correção.
- O laboratório criou um espelho local em `C:\QuasarGames\RE4`, com links
  para os arquivos grandes. Não houve cópia integral dos aproximadamente
  58 GB do pacote do jogo. Para instalação simples, a orientação publicada
  é copiar a pasta completa para C:; não copiar sobre o espelho existente.
- Foram observados 20,4 FPS na floresta e, em outra fase após esfriar,
  30,9–37,8 FPS. Não são um A/B de código. Tetos de GPU de 252 MHz e CPU
  perto de 1,344 GHz foram confirmados por SDHMS/SIOP/HYPER-HAL; depois a
  GPU chegou a 900–1095 MHz. Nenhum controle térmico foi alterado.

O sistema confirmou um encerramento **LOW_MEMORY às 16:59:03**. Outra
captura terminou como **EXIT_SELF às 17:22:17**; não classificar todos os
encerramentos como falta de RAM. No monitor da tentativa 38, alocação GPU
subiu aproximadamente de 2,67 para 5,66 GiB e o processo chegou a cerca de
2,39 GiB de swap. RSS, swap e alocação GPU não são contadores somáveis de
RAM física. A otimização de texturas não elimina toda a pressão de memória.

O atraso de entrada continua sem medição de ponta a ponta. `AppVsync=1`
foi encontrado no arquivo; a comparação com VSync desligado ficou pendente.
Não foi confirmado que a opção tenha sido alterada. O orçamento ADPF de
30 FPS é uma sugestão ao Android, não um limitador de FPS.

## Wine e outras evidências

A [investigação de NtContinue](wine-ntcontinue-server-calls-20261018.md)
identificou duas consultas ao wineserver por retorno de exceção nesse fork
ARM64EC. Foi instalada apenas a otimização do pseudo-handle da própria
thread, sobre a biblioteca exata do telefone, com backup e guarda por hash.
O candidato `8a49f07b92d2d45524bcb2cabd3ca0bb0a280caf69b31486bd8aef5af34ce389`
passou em 36 casos de emulação ARM64 com chamadas Wine simuladas e em
carregamento Android. A otimização adicional de suspend poll não foi
instalada. Não há ganho estável de FPS demonstrado, nem validação de
suspensão concorrente real. Esse Wine experimental não faz parte do ZIP.

O Wine 10 upstream do build alternativo usa protocolo diferente do fork
instalado; seu `ntdll.so` não pode substituir diretamente a biblioteca do
telefone. A [tentativa FUSE no Wine](wine-fuse-case-scan-20261018.md) preserva
essa limitação. A correção entregue no driver usa o marcador, não esse build.

A [análise XVKD3D/GoW Ragnarök](xvkd3d-gowr-memory-20261017.md) preserva a
distinção entre o pacote WCP fornecido e a versão usada no crash. A assertion
`vkDestroySurfaceKHR` foi relatada com Quasar 0.4.5, mas não com aquele WCP;
não foi estabelecida causa no driver. O patch de orçamento/alocação VKD3D
não foi transplantado cegamente para RADV. O relato posterior do usuário
também impede classificar os defeitos de água, plantas e texto de Zelda como
resolvidos pela correção de cabelos/frente-verso de outro jogo.

### Zelda: resultado do jogo preservado

O usuário relatou flicker na água, plantas com texturas quebradas e defeitos
nas caixas de texto, além de um episódio de 0 FPS na entrada de uma cutscene.
A mesma entrada não pôde ser repetida naquele momento. Segundo o usuário,
Jim e stock exibiam corretamente os três materiais no mesmo telefone; os
ajustes de precisão e os testes posteriores de DCC não resolveram o defeito
relatado no Quasar. As capturas ADB originais permanecem locais. A correção
frente/verso de Soula foi mesclada antes do 0.4.5, mas o relato posterior do
usuário invalida a inferência de que corrigir cabelos em outro jogo teria
corrigido Zelda. Não há causa ou correção final demonstrada para esses erros.

## Perfil automático e variáveis finais

`vk_xclipse_reengine_app_defaults()` roda no início de `radv_CreateInstance`,
antes da criação do cache Mesa. O basename de `/proc/self/cmdline` deve ser
exatamente `re4.exe`, sem distinguir maiúsculas/minúsculas. Aceita caminhos
Windows e Unix. O padrão é `MESA_SHADER_CACHE_MAX_SIZE=2G`; valores manuais,
inclusive vazios e o nome legado `MESA_GLSL_CACHE_MAX_SIZE`, são preservados.
Os 2 GiB são limite de armazenamento em disco, não uma reserva de RAM.

Unroll parcial **8** no Xclipse 940 e FUSE fix **ligada** já eram padrões;
não foi mudado o compilador nesta última atualização. O UUID de pipelines
permaneceu `082f798adbd1f28276ad9acccb6fe7a9`, igual ao R4 REEngine.

Das 16 entradas enviadas, 15 podem sair do campo manual usando o novo driver
e o [preset FEX](../../packages/quasar940-adrenotools/quasar4-r4-re4-auto-20261018/presets/fexcore_RE4-Quasar.wbp):

| Entradas | Destino |
| --- | --- |
| Sete `FEX_*` | Preset: DiskCache 1, TSO 1, HalfBarrier 1, VectorTSO 0, MemcpySetTSO 0, Multiblock 1, X87ReducedPrecision 1 |
| `WRAPPER_MAX_IMAGE_COUNT=0`, `MESA_SHADER_CACHE_DISABLE=false` | Valores padrão |
| `ZINK_DESCRIPTORS=lazy`, `mesa_glthread=true` | Não participam do caminho D3D12/VKD3D Vulkan |
| `WINEESYNC=1` | Padrão do launcher cmod de referência; em outro fork, confirmar ou manter explícito |
| `QUASAR_PARTIAL_UNROLL=8`, `QUASAR_REENGINE_FUSE_FIX=1` | Padrões do driver |
| `MESA_SHADER_CACHE_MAX_SIZE=2G` | Perfil automático do RE4 |

Para manter o cache VKD3D já preparado, permanece no Winlator:

```ini
VKD3D_SHADER_CACHE_PATH=D:\quasar-re4-cache-v301-unroll0
```

A VKD3D lê essa opção no ambiente Windows do Wine. Alterar `setenv` no
driver nativo não é uma forma validada de configurá-la. Sem caminho explícito,
a [VKD3D 3.0.1 usa o diretório de trabalho](https://github.com/HansKristian-Work/vkd3d-proton/blob/v3.0.1/libs/vkd3d/cache.c#L2930).
Não renomear nem apagar o cache existente. O sufixo `unroll0` é apenas o
nome histórico da pasta. O preset foi preparado no formato `.wbp` observado
na exportação do Winlator; a importação/seleção do arquivo final no aparelho
não foi confirmada. Remover opções FEX duplicadas permite que o preset governe
os valores. A configuração reduzida não acrescenta logs de diagnóstico.

## Validação e reprodução

O perfil automático passou em dez cenários: caminho Windows, maiúsculas e
espaços, Unix, nome simples, falso sufixo `.exe.bak`, outro jogo, diretório
com nome `re4.exe`, valor manual 512M, valor vazio e override legado.
Cada processo criou nove instâncias, incluindo chamadas em oito threads.
O controle com a biblioteca anterior confirmou a preservação do UUID.
Frente/verso e os 40 casos de arrays compartilhados passaram no novo
binário. Os seis contadores GPU foram iguais antes/depois. Jogos, FPS no
novo ZIP e CTS não foram testados nessa última etapa.

[Evidências públicas revisadas](../../reports/validation-20261018/README.md)
guardam resultados e hashes de originais. Capturas de jogos, preferências
do aplicativo, dumps, bibliotecas e grandes buffers de readback permanecem
locais. O Git contém fontes, testes, perfis pinados, preset e metadados dos
pacotes. Os scripts usam `QUASAR_ADB_SERIAL` para o alvo ADB e
`QUASAR_DEVICE_SERIAL` para a guarda de identidade; configure-os localmente.

```powershell
python quasar/scripts/mesa-source.py
./quasar/scripts/build-vendored-mesa.ps1 `
  -OutputDirectory quasar/build-r4-re4-auto-20261018/driver `
  -GlslangDirectory C:/tools/glslang-16.6.0/bin `
  -PythonPackages C:/tools/python-packages `
  -Ninja C:/tools/python-packages/bin/ninja.exe
```

Use saída nova. O perfil ativo é
`quasar/radv-integration/vendored-mesa-r4-re4-auto-20261018/source.json`,
com 13.017 entradas. Strip, probe e validação por hash antecedem o
empacotamento em `package-re4-auto-profile.py`; os caminhos do laboratório
nesses helpers precisam corresponder ao ambiente local. Dependências:
NDK r29, Android API 34/arm64, Python/Meson/Mako/PyYAML, Ninja e glslang 16.6.0.

Testes futuros continuam registrando temperaturas, sem pausas automáticas
por bateria ou temperatura, conforme [AGENTS.md](../../AGENTS.md). Controles
Android/kernel permanecem intactos; checagens de processo concorrente,
timeout, identidade, readback e falhas GPU continuam aplicáveis.

O próximo trabalho de jogo é verificar o novo perfil em abertura real do
RE4 e comparar a mesma cena, preservando save e cache. Pressão de memória,
estabilidade prolongada e atraso de entrada exigem suas próprias medições.
