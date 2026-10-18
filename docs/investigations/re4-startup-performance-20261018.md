# RE4 Remake: abertura e desempenho em 2026-10-18

## Estado da investigação

A abertura foi corrigida no Wrapper, preservando os subgrupos Vulkan reais do
Quasar. O usuário confirmou que o RE4 abriu com a VKD3D 2.8. Depois solicitou
voltar à **3.0.1 ARM64EC instalada**.

**Causa principal do FPS baixo encontrada (tentativas 29–31):** o RE Engine
verifica continuamente sobrescritas soltas em `natives/STM/...`; a pasta não
existe e o jogo está em `/storage/emulated` (FUSE do MediaProvider). Para cada
verificação o Wine fazia `stat`, abria e **listava a pasta raiz do jogo**
procurando "natives" com outra grafia. As threads de tarefas do jogo ficavam
presas nesse FUSE e a thread principal girava esperando por elas. Detalhes e
medidas na seção "Gargalo real: verificações de arquivos soltos pelo FUSE".
Com `natives/STM/.ciopfs` o FPS foi de 6,4 para 14,5 na mesma cena, sem
reiniciar o jogo. Os limites seguintes são o custo restante do FUSE e os
tetos de frequência do GOS (GPU 252–450 MHz, CPU 864 MHz no menu).

Dispositivo: SM-S926B, Xclipse 940, Winlator 7.1.4x-cmod, Wine 10 ARM64EC,
FEX 2610-0. Todos os artefatos citados abaixo ficam em
`artifacts/re4-startup-20261018/`. Não houve troca do binário Quasar nesta
investigação nem alteração de controles térmicos do Android/kernel.

Atualização: na tentativa 25 também foi corrigido o carregamento da API
Android de dicas de desempenho pelo Wrapper. O log do RE4 passou a
confirmar ADPF ativo em 8 threads. O ganho de FPS ainda não foi estabelecido.

## Correção da abertura

O Wrapper instalado originalmente retornava tamanho de subgrupo 64, mas
zerava `supportedStages` e `supportedOperations`, tanto nas propriedades
individuais quanto em `VkPhysicalDeviceVulkan11Properties`.
Na VKD3D 2.8 isso desabilitava WaveOps e limitava o shader model natural a 6.0.
A opção de feature level 12_1 não corrigia a avaliação anterior de WaveOps.
O jogo mostrava a mensagem de GPU não suportada.

Foi reaproveitado o patch existente
`quasar/wrapper-integration/quasar4-sm66/0002-quasar940-preserve-subgroups.patch`,
que preserva as capacidades reais para o identificador Quasar Xclipse 940.
Os probes Vulkan e D3D12 comprovaram operações `0x7ff`, estágios `0x3fff`,
WaveOps ativo e shader model natural 6.6 na VKD3D 2.8. A 3.0.1 reportou 6.8
sem o antigo override `VKD3D_SHADER_MODEL=6_6`.

Duas falhas de empacotamento também precisaram ser corrigidas:

- O build com `android-strict=true` ocultava `VK_KHR_load_store_op_none`,
  necessário pelo DXVK instalado. O candidato usa `--no-android-strict`.
- O script havia convertido os stubs Android de link compartilhado em
  bibliotecas estáticas, incorporando implementações vazias de funções como
  `AHardwareBuffer_allocate`. Isso causava falha em `vkCreateSwapchainKHR`.
  Os stubs voltaram a ser compartilhados; as funções Android críticas agora
  são imports resolvidos pelas bibliotecas reais do aparelho.

O build verifica as dependências Android e os imports antes de publicar o
artefato. Os dois probes compilaram com `-Wall -Wextra -Werror`.

Binários e recuperação:

| Componente | SHA-256 |
| --- | --- |
| Wrapper original | `fd7e6efc219b63017dab830ccfb58f36d141faaa45b81bf128c7a2e85d0de7dd` |
| Wrapper com correção de subgrupos | `2d4bced05beae3a36d123635951590a0ec71e469afac396d31d18eae67fed0d2` |
| Wrapper com correção ADPF, instalado na tentativa 25 | `4a8d3f760d29dbe41504c5675be4e7281c3b095e0bc79778f0c928475477dcfd` |
| Quasar R4, sem alteração | `09736ef61df8b97b430e9353b3c2c019e2a37d303c3783f1059f3076c5a7463b` |

Wrapper local: `quasar/build-re4-startup-20261018/libvulkan_wrapper.so`.
Instalado em `/data/user/0/com.winlator.vanilla/files/imagefs/usr/lib/libvulkan_wrapper.so`.
Backup e `restaurar.sh` em
`/data/user/0/com.winlator.vanilla/files/quasar-backups/re4-wrapper-subgroups-20261018`.
O candidato estático com falha foi preservado com sufixo `.static-FAILED.so`.
As tentativas 12 e 13 usaram esse candidato com falha; não são resultados
válidos do Wrapper final. A partir da 14 foi usado o Wrapper final.

## CPU: compilação inicial e execução posterior são fases diferentes

Perfis `simpleperf`, evento `cpu-clock:u`, 12 segundos, 200 Hz, com símbolos
do mesmo build Quasar não removidos:

| Tentativa / artefato | CPU de usuário acumulada | Quasar nas amostras | JIT desconhecido nas amostras |
| --- | ---: | ---: | ---: |
| 2.8 / `performance-28` | 23,395 s | menos de 1% | 83,80% |
| 3.0.1 inicial / `performance-301-live` | 51,260 s | 52,63% | 25,56% |
| 3.0.1 posterior / `performance-unroll0` | 14,770 s | 0,71% | 81,48% |

No segundo perfil, três threads compilavam de fato dentro do Quasar.
Os símbolos incluem `match_expression`, `nir_algebraic_impl`,
`dce_cf_list`, `hash_instr`, propagação de cópias e alocação de registradores
ACO. Portanto houve custo substancial de compilação, não apenas uma
suposição a partir do uso total de CPU.

No terceiro perfil a compilação pesada já havia cessado, mas o FPS continuou
baixo. O tempo de CPU passou a se concentrar em código JIT do FEX. Isso
**não prova**, sozinho, que essa thread limite o tempo de cada quadro.
O jogo também pode gastar CPU em espera ativa enquanto a GPU trabalha.

Na 2.8, amostras ptrace breves mapearam blocos JIT para os endereços guest
`0x143a03030` (fila de trabalho, operações LOCK/CAS) e `0x1477f3df0`
(laço SIMD/memória). Não há símbolos do jogo que permitam chamar o segundo
de decodificador de vídeo. Os samplers se desconectaram após a leitura.

## Clocks, memória e falhas

Foram observados limites de frequência efetivos, não apenas clocks ociosos:
em alguns intervalos os clusters grandes tinham máximo de 768–1152 MHz e
a GPU máximo de 252 MHz. Depois, sem outra mudança entre as capturas, os
limites subiram para 2112 MHz na CPU e 450 MHz na GPU; uma captura do menu
mostrou 10,5 FPS, e o usuário relatou subida para 11 seguida de queda.
As cenas/intervalos não foram fixados para uma comparação causal.

Temperaturas foram registradas (incluindo bateria 46,9 °C às 12:46), sem
interromper testes nem alterar os controles térmicos, conforme preferência
do usuário. Não há evidência de que a temperatura explique sozinha todo o
desempenho ruim.

Uma execução anterior chegou a aproximadamente 5,11 GiB de alocações GPU,
com `MemAvailable` de 811716 KiB, antes do encerramento relatado pelo usuário.
Isso comprova pressão de memória, mas não foi capturada uma linha de LMKD
que estabeleça o mecanismo do encerramento. Em capturas posteriores a
alocação GPU ficou em torno de 3,1 GiB e `MemAvailable` de 2,4–2,6 GiB.
Não somar PSS e memória GPU indiscriminadamente.

Os contadores de falhas permaneceram em `GHG_S1,GTO_S1`, demais quatro zero,
durante os testes registrados; não apareceu incremento novo.

## Ajustes experimentais e limites da comparação

- Logs de shader e rastreamento de memória foram desligados nas rodadas de
  desempenho. O log inicial de shader chegava a dezenas de MB.
- `disablePresentWait=1` não mostrou ganho claro na 2.8.
- Ativar VectorTSO e MemcpySetTSO não mostrou ganho claro; voltaram a zero.
- Na tentativa 19, o limite de cache Mesa em disco passou de 512 MB para
  2 GB. O cache anterior ocupava cerca de 547124 KiB. Esse limite não é uma
  reserva de RAM.
- A mesma tentativa desligou o partial unroll compute existente no R4
  (`QUASAR_PARTIAL_UNROLL=0`, padrão do R4: 8). A opção integra o UUID de
  cache do driver. Como houve troca de opção, cache e fase de compilação,
  a redução de CPU entre os perfis **não pode ser atribuída isoladamente**
  ao partial unroll.
- Os caches existentes foram preservados. A 3.0.1 com caminho explícito usa
  `vkd3d-proton.re4.exe.cache[.write]`, e não o nome genérico da 2.8.
  O `.write` da tentativa 19 chegou a 1760344 bytes.
- Tentativa 20: teste isolado de `FEX_TSOENABLED=0`, mantendo os demais
  ajustes da 19. É um diagnóstico de custo da ordenação de memória; a
  documentação do FEX alerta para incompatibilidade com aplicações
  multithread. O perfil `performance-tso0` registrou 14,240 s de CPU em
  12,010 s, contra 14,770 s no perfil anterior (intervalos diferentes).
  A captura do menu ficou em 9 FPS, GPU 400 MHz e ocupação 100%. Não houve
  ganho claro; a opção foi restaurada para `FEX_TSOENABLED=1` na tentativa
  21. O teste reforça que predominância do JIT no perfil de CPU não
  estabelece, por si, o gargalo do quadro.
- Tentativa 22: restaurado `QUASAR_PARTIAL_UNROLL=8`, mantendo TSO ativo.
  `performance-unroll8` mediu 14,240 s de CPU em 12 s, com 0,81% das
  amostras no Quasar e 82,48% no JIT. Capturas do menu: 7,7 e 5,4 FPS,
  com clocks variáveis. Logo, compilação leve após aquecimento também
  ocorre com o padrão 8; não é evidência de ganho exclusivo do valor 0.
  Uma série de 24 leituras de GPU teve ocupação média de 33,25%, com
  intervalos ociosos e clocks de 0 a 350 MHz. As leituras isoladas de
  98–100% não representam todo o intervalo.
- Tentativa 23: `VKD3D_CONFIG=single_queue`, documentado pela VKD3D para
  não usar filas assíncronas de compute/transferência. A captura mostrou
  5,7 FPS; 24 leituras deram ocupação média GPU 60,75%, com clocks de 0
  a 400 MHz e limite de 400–450 MHz. Não houve ganho claro. Os limites
  e intervalos diferem do teste anterior, impedindo comparação causal
  por ocupação ou clock normalizado apenas.

O log cria inicialmente a swapchain em 1920×1080 e depois a redimensiona
para 1280×720 nas tentativas 19–23. A primeira linha isolada não demonstra
que o menu esteja sendo renderizado em 1080p. Da mesma forma, a mensagem
`Ensure maximum latency ... with KHR_present_wait` é incondicional na
inicialização da VKD3D 3.0.1; sua presença não prova que o override do
Wrapper para desabilitar present wait foi ignorado.

## ADPF: correção de integração confirmada na tentativa 25

O log `RADV_ADPF` falhava em todas as execuções anteriores com
`libandroid retry failed after a verified LOCAL platform dependency`.
O probe `quasar/tools/android-adpf-loader-probe.c` reproduziu a cadeia:

1. No ambiente Android normal, a biblioteca pública `libandroid.so` abre.
2. Com `LD_LIBRARY_PATH` do Wine, a dependência `libsqlite.so` resolve um
   OpenSSL incompatível e falta `OpenSSL_add_all_algorithms`.
3. No namespace padrão, o fallback existente com a biblioteca crypto do
   sistema em escopo LOCAL permite carregar a API.
4. Dentro do namespace isolado do AdrenoTools, o mesmo fallback não corrige
   a resolução da biblioteca pública. Tentar o caminho absoluto encontra
   outra restrição de dependência (`android.hardware.power-V7-ndk.so`).
5. Preparar a API no namespace do Wrapper antes de carregar o driver faz
   o namespace isolado reutilizar a mesma API pública já carregada. Os
   endereços de `APerformanceHint_getManager` coincidiram nos dois lados.

A correção está em
`quasar/wrapper-integration/quasar4-sm66/0003-quasar-host-android-performance.patch`,
com hashes e opções de build no perfil
`re4-adpf-source-profile-20261018.json` do mesmo diretório. O Wrapper chama
o loader existente uma vez, somente para `vulkan.quasar.so`, antes do
carregamento pelo AdrenoTools. A API e sua dependência mantêm referências
durante a vida do processo. Não há injeção de símbolos GLOBAL, substituição
de bibliotecas Wine nem alteração de controles térmicos.

Build incremental passou; as dependências Android continuam compartilhadas
e `AHardwareBuffer_allocate`, `hw_get_module` e `property_get` continuam
imports. O patch passou em `git apply --check`. O teste existente
`android_performance_loader4_device.c` passou nos dez cenários, incluindo
recusa de biblioteca crypto estrangeira. O novo probe compilou com
`-Wall -Wextra -Werror` e rodou nos ambientes normal, Wine e AdrenoTools.

Na execução real do RE4, o log passou a:
`on: target 30 fps (33.3 ms), 8 threads, present tid 3652, rescan 1 s`.
`dumpsys performance_hint` confirmou sessão do PID 3574, UID 10459, permitida
pelo estado do processo e sem pausa forçada. Isso comprova a integração;
o alvo de 30 FPS é a duração informada à API, não uma medição de FPS.

O perfil `performance-adpf` capturou 17,960 s de CPU em 12 s. Nessa fase
havia decodificação de vídeo: `libavcodec` consumiu 28,42% das amostras e
`libgstvideo` 7,24%, com imagens de transição preta. Não comparar esse
intervalo diretamente com os perfis anteriores do menu. A captura seguinte
do menu (`attempt25/screen-final.png`) mostrou **6,7 FPS**. Portanto o
desempenho continua sem solução demonstrada, apesar da integração corrigida.
Os contadores de falha da GPU continuaram sem incremento.

O novo Wrapper é `quasar/build-re4-startup-20261018/libvulkan_wrapper.adpf.so`,
SHA-256 `4a8d3f760d29dbe41504c5675be4e7281c3b095e0bc79778f0c928475477dcfd`.
O backup da versão anterior e `restaurar.sh` estão em
`/data/user/0/com.winlator.vanilla/files/quasar-backups/re4-wrapper-adpf-20261018`.
O instalador agora aceita candidato, hashes e rótulo explicitamente, mantém
as verificações de identidade e recusa instalação com processo Windows ativo.

Estado deixado na tentativa 25: VKD3D **3.0.1 ARM64EC**, Quasar R4 original,
Wrapper com ambas as correções, TSO ativo, partial unroll padrão 8,
`VKD3D_CONFIG` vazio (teste single_queue revertido), cache Mesa em disco
limitado a 2 GB e caches anteriores preservados.

## Continuação: localização das esperas por quadro

O usuário pediu para continuar até corrigir o desempenho. Foi criado um
diagnóstico temporário de duração das chamadas Vulkan, com ferramentas em
`quasar/tools/wrapper-frame-trace.{c,h}` e
`quasar/tools/summarize-wrapper-frame-trace.py`.

A tentativa 26 usou Wrapper diagnóstico
`21356d019c217219f702c1717467202bc1862e8a3e7291e35844bd124b6514bc`.
Uma janela de 20 s registrou 158 apresentações (7,89 por segundo), intervalo
médio de 126,7 ms. As medianas foram aproximadamente 0,09 ms por QueueSubmit2,
0,32 ms por QueuePresentKHR e 11,2 ms por WaitForFences; as maiores esperas
registradas ficaram perto de 30 ms. Esses tempos de chamadas CPU não
estabelecem o tempo total de execução da GPU.

**Limitação importante:** o usuário confirmou que a imagem ficou preta
sozinha no menu durante essa execução. A tentativa 26 não serve como
benchmark visual válido do menu. O Wrapper foi revertido para o anterior
(`4a8d3f...`) na tentativa 27; a imagem do menu voltou (captura 6,9 FPS).
O perfil e o log da 26 foram preservados para investigar a regressão.
Não concluir que a espera restante está no jogo somente com esses dados.

`performance-trace26` mediu 11,895 s de CPU em 12 s. O hot spot continuou
no FEX, thread Linux 9960, Windows TID 0x168. Uma amostra de registradores
confirmou o guest RIP `0x143a03030`, a rotina de busca/execução de tarefas;
o mesmo TID aparece criando a swapchain. Isso sugere espera ativa da
thread de renderização, mas não distingue a causa da espera.

Para medir GPU foram criados `wrapper-gpu-trace.{c,h}` e
`wrapper-gpu-timing-probe.c`. O diagnóstico, somente quando ativado por
variável, envolve um número limitado de submissões em timestamps nativos,
lê os resultados depois de concluir a fila e destrói os recursos. Não
reutiliza consultas nem command buffers ainda pendentes. O probe nativo
passou com dois pares de timestamps, período de 39,0625 ns, sem incremento
dos contadores de falha. Os resultados estão em
`wrapper-frame-trace-source/gpu-native-probe-v2.{txt,jsonl}`.

O código de diagnóstico está sendo ajustado para manter os pontos de
entrada e o caminho de dispatch originais, inserindo os timers dentro
das funções existentes do WSI. Também foi trocada a gravação linha a
linha em `/sdcard` por buffering e destino privado do app, para reduzir
interferência de I/O. Não se trata de uma correção de FPS aprovada.
O Wrapper de uso normal continua sendo o da tentativa 25/27, com abertura
e ADPF corrigidos.

## Fontes primárias

- [Wrapper na revisão usada](https://github.com/leegao/gamenative-wrapper/blob/b8663654f7eacad900d2a23958422c64878fdf79/src/vulkan/wrapper/wrapper_physical_device.c)
- [Avaliação das capacidades na VKD3D 2.8](https://github.com/HansKristian-Work/vkd3d-proton/blob/v2.8/libs/vkd3d/device.c)
- [Configuração e semântica das opções FEX](https://github.com/FEX-Emu/FEX/blob/main/FEXCore/Source/Interface/Config/Config.json.in)
- [Opções da VKD3D 3.0.1](https://github.com/HansKristian-Work/vkd3d-proton/blob/v3.0.1/README.md)
- [Inicialização de sincronização da swapchain](https://github.com/HansKristian-Work/vkd3d-proton/blob/v3.0.1/libs/vkd3d/swapchain.c)

## Gargalo real: verificações de arquivos soltos pelo FUSE (tentativas 29–31)

### Diagnóstico

Os perfis anteriores já mostravam a thread principal com ~60% das amostras em
**um único endereço JIT**. Os bytes guest salvos (`performance-28/hot4143-guest.asm`)
mostram que é a tradução (`LDADDAL`) de `lock inc [rsp+0x48]` dentro de uma rotina
"tenta retirar tarefa da fila" que retorna vazia (`xor al,al; ret`). Ou seja, espera
ativa por tarefas, não trabalho. Na tentativa 26, todo o trabalho Vulkan de um quadro
de ~130 ms era enviado em ~4 ms e a GPU terminava em 10–15 ms (`attempt26`, união dos
intervalos pendentes = 10,6% do tempo). Mesmo a **tela preta de carregamento** rodava
a 6,4–7,6 FPS: o limite não dependia do custo de desenho.

Foram criados `quasar/tools/winlator-thread-state-sampler.c` (estado, CPU, schedstat,
`wchan` e syscall bloqueada de todas as threads a cada 4 ms) e
`quasar/tools/analyze-thread-states.py`. Na tentativa 29 (`threads-load.txt`,
`threads-black2.txt`) as threads de tarefas acordavam juntas a cada ~112 ms e ficavam
bloqueadas em `fuse_simple_request`: `getdents64` (~55% das esperas) e `openat`
(~25%). `quasar/tools/winlator-path-probe.c` lê o caminho das syscalls bloqueadas em
`/proc/<pid>/mem` (com o tag do byte alto dos ponteiros Android removido). Resultado
(`paths-black2.txt`): `getdents64` na **pasta raiz do jogo** e `newfstatat` em
`natives/STM/_Authoring/.../DLC_40xx/DLC_40xx.scn.20` e `natives/STM/_Chainsaw/...`.

Mecanismo no Wine 10 (`dlls/ntdll/unix/file.c`, `find_file_in_dir`): quando o `stat`
de um componente falha, o Wine procura a grafia por varredura do diretório. Como
`natives` é um nome 8.3 válido, a varredura acontece sempre; para nomes longos ela só
é pulada se `get_dir_case_sensitivity()` disser que o diretório não diferencia
maiúsculas, o que no Linux exige casefold ext4/f2fs ou, em FUSE, um arquivo `.ciopfs`
no diretório. O armazenamento compartilhado do Android já é case-insensitive (o
`ls` de `RE4.EXE` e `Re_Chunk_000.PAK` funcionou), então a varredura era desperdício.
Cada busca passava por várias idas ao MediaProvider (o FUSE do Android), que chegou a
**88% de CPU** só atendendo o jogo.

### Correções e medidas

1. `natives/STM/` vazio + arquivo vazio `natives/STM/.ciopfs` na pasta do jogo.
   Aplicado com o jogo rodando, na mesma tela preta: **6,4 → 14,5 FPS**
   (`attempt29/screen-before-ciopfs.png`, `screen-after-ciopfs.png`). `getdents64`
   desapareceu; restaram `stat`, `open`, `ioctl` e `fstatfs` pelo FUSE por busca.
2. Espelho local `C:\QuasarGames\RE4` (`quasar/scripts/create-re4-local-mirror.py`):
   um link simbólico por entrada da pasta original, sem `natives`, dentro do
   `drive_c` do Winlator (armazenamento do app, sem FUSE). Os `.pak` continuam no
   mesmo lugar, sem cópia. O atalho passou a apontar para o espelho
   (`configure-re4-attempt.py --exec-path`, backup do atalho em
   `quasar-backups/re4-startup-20261018-attempt31`). Tentativa 31: nenhuma busca
   bloqueada encontrada, MediaProvider **0% de CPU**, tela de título em ~30 s
   (antes ~80 s) a **19,4 FPS** com GPU a 500 MHz.

### O que limita agora

Com a espera removida, a GPU ficou **100% ocupada** no menu, e o FPS passou a
acompanhar o teto de frequência do GOS/IPM (`attempt31/gos-log.txt`):

| Hora | Teto GPU | Teto CPU (X4) | FPS observado |
| --- | ---: | ---: | --- |
| 14:05:39 | 500 MHz | 2496 MHz | 19,4 (título) |
| 14:05:48 | 450 MHz | 1152 MHz | — |
| 14:06:14–42 | 350–450 MHz | 1536–1728 MHz | 7,9–8,6 (opções gráficas) |
| 14:07:06 | 315 MHz | 2112 MHz | — |

O máximo do chip é 1095 MHz na GPU e 3,2 GHz no X4. Temperaturas no período: AP
56–58 °C, bateria 48 °C. As cenas não são idênticas; o título e a tela de opções têm
custos diferentes. Próximos passos: tirar o Winlator da gestão do GOS (ajuste do
usuário no aparelho) e reduzir a carga da GPU nas opções do jogo (modo de
renderização entrelaçado, qualidade da imagem abaixo de 100%, sombras de contato).
Configurações vistas na tentativa 31: FSR1 desligado, imagem 100%, modo Normal,
antisserrilhamento desligado, texturas/malha/sombras baixas, cache de sombras e
sombras de contato ligados.

Reverter: apagar `natives/` da pasta do jogo, rodar
`create-re4-local-mirror.py --remove` e restaurar `before.desktop` do backup da
tentativa 31.

## Gameplay (14:28, `artifacts/re4-startup-20261018/gameplay-01/`)

Primeira cena jogável (Leon na floresta), iniciada pelo usuário a partir do espelho
local: **20,4 FPS** (`now.png`). Antes da correção do FUSE, o menu ficava em 6–7 FPS.

- GPU: 16 leituras em ~6 s, ocupação 97–100% com o teto do GOS em 315 e depois
  252 MHz (`clocks.txt`). A GPU limita o quadro no teto atual.
- CPU: todos os clusters com teto de 1344 MHz. As 8 threads de tarefas ficaram
  17–30% do tempo na fila de execução, contra 10–27% rodando (`threads.txt`):
  há disputa de CPU. Perfil (`perf.data`): JIT/FEX 77% + 5% runtime FEX,
  Quasar 2,8%, d3d12core 2,4%.
- Memória: `MemAvailable` 1,16 GB, swap usado ~4,4 GB.

Uma thread do jogo chama `NtGetContextThread`/`NtQueryInformationThread` em laço
(padrão de anti-tamper/anti-debug). No Wine cada chamada é um pedido ao wineserver:
~50 mil pedidos/s, wineserver com ~40% de um núcleo (90% no kernel). Esse custo
existe em todas as rodadas e disputa CPU com as threads de tarefas.

Abertura intermitente: duas reaberturas pelo usuário ficaram pretas por vários
minutos (thread principal na espera ativa de tarefas; numa delas as threads de
tarefas ocupadas, na outra todas dormindo e só o laço de anti-tamper ativo). Três
aberturas por script chegaram ao título (30–48 s). Causa ainda não isolada;
`quasar/scripts/re4-launch-trials.py` automatiza a contagem (interrompido para não
atrapalhar o usuário).

## Winlator fora do GOS (14:30–14:36, `artifacts/re4-startup-20261018/gameplay-02/`)

O usuário removeu o Winlator da gestão de jogos da Samsung. Log do GOS às 14:30:58:
`onPackageCategoryChanged(). packageName: com.winlator.vanilla ... prevCategory=game,
newCategory=undefined`. Na abertura seguinte (14:31:57) não houve mais nenhuma linha
`IPM` para o Winlator. Os tetos subiram em seguida (GPU 252 → 500 → 700 → 900 MHz,
CPU 1344 → 1536 MHz, `clocks-launch.txt`).

Com o jogo quente, o teto seguinte veio do controle térmico (SDHMS/SIOP), não do GOS:
`limitGPUFreq:: freq = 450000`, depois `400000`, enviados ao HYPER-HAL como
`SIOP_GPU_FREQ_MAX` (`caps-log.txt`). Nesse momento: GPU 67 °C, bateria 45 °C,
descarregando ~1,8 A; `gpu_siop_max_clock` continuou sem limite próprio. Os controles
térmicos não foram alterados (preferência registrada em `AGENTS.md`). A cutscene de
abertura rodou a 16,3 FPS com GPU 99% ocupada a 650 MHz. O RE4 ocupava 5,4 GB de RSS e
o sistema 1,5 GB de `MemAvailable` (`meminfo-rss.txt`).

## Continuação às 16:46–17:05: Wine, atalhos e memória

ADB reconectado em `[ADB_TARGET]`, identidade `[DEVICE_SERIAL]` confirmada.
O estado encontrado já incluía o driver REEngine de SHA-256
`0e1fc1ae4ba8a2ba40117f0517c53b6e2383f87c873e25b82529ea8598f8869f`,
o marcador `natives/STM/.ciopfs` e o Wrapper ADPF estável `4a8d3f...`.
Logo, a queda de desempenho não era explicada pela ausência desse marcador.

A sessão inicial apresentou tela preta congelada, GPU ociosa e baixo uso de
CPU. A tentativa 35 reabriu pelo espelho local e apresentou FPS alto em tela
preta. Isso não é benchmark válido de renderização. O wineserver chegou a
38,7% de um núcleo no top capturado, reforçando a investigação do custo de
retorno de exceções.

Foi construída e instalada somente a primeira otimização do Wine: evitar a
consulta ao servidor para reconhecer o pseudo-handle da própria thread em
NtGetContextThread. Detalhes e limites em
[Wine NtContinue](wine-ntcontinue-server-calls-20261018.md). Candidato
`8a49f07b...`, backup original em `quasar-backups/re4-wine-self-context-20261018`.
36 casos de emulação ARM64 passaram e o carregamento Android passou antes
da instalação. Não foi instalada a otimização adicional do suspend poll.

A tentativa 37 alcançou um aviso renderizado do jogo, mas o usuário relatou
encerramento. `dumpsys activity exit-info` confirmou **LOW_MEMORY**, às
16:59:03, no processo principal do Winlator (PID 13321). Esse registro é
evidência direta que faltava nas rodadas anteriores. A captura após o
encerramento já encontrou uma nova abertura iniciada pelo usuário.

Essa abertura pelo C: usou um novo `RE4.desktop` sem `[Extra Data]` e herdou
o container: VKD3D 2.8, `VKD3D_SHADER_MODEL=6_6`, cache Mesa de 512 MB e
present wait não desabilitado. O atalho `RESIDENT EVIL 4.desktop` usava
3.0.1 ARM64EC, sem esse override de shader e com outras opções. O log do
Winlator também registra a criação do atalho pelo gerenciador. Portanto,
essa comparação tinha versões/configurações diferentes, além do caminho.

Na tentativa 38 foi reaberto o perfil 3.0.1 ARM64EC. Os campos `[Extra Data]`
desse atalho foram copiados para `RE4.desktop`, com leitura de confirmação
e backup em `quasar-backups/re4-sync-shortcuts-20261018`. O container e o
atalho de Miles Morales não foram alterados. Evidência local em
`artifacts/re4-startup-20261018/shortcuts-synchronized/`.

O novo monitor somente de leitura registrou 120 s na tentativa 38. A
alocação GPU por PID cresceu aproximadamente 2,67 → 4,17 → 5,17 → 5,66 GiB;
o processo passou de 2,28 GiB RSS sem swap para cerca de 0,36 GiB RSS e
2,39 GiB em swap. `MemAvailable` caiu para aproximadamente 0,78 GiB.
A sessão terminou perto de +64 s e a memória disponível voltou a ~7,1 GiB.
Não somar diretamente os contadores de GPU, RSS e swap como RAM física.
A causa precisa desse segundo encerramento exige consultar seu exit-info;
o primeiro já foi confirmado como LOW_MEMORY.

As leituras de GPU permaneceram em `GHG_S=2, GPF_S=1, GTO_S=1`, demais zero,
durante esta continuação. Esses números já estavam assim ao reconectar;
não atribuir os incrementos em relação à manhã a esta correção. Temperaturas
foram registradas sem interrupção automática e sem alterar controles térmicos.

O usuário pediu um texto de configuração para compartilhar, incluindo as
variáveis e orientação simples para copiar a pasta completa para C:.
Texto em [configuração](re4-configuracao-20261018.txt), com o estado de
validação explícito. A cópia completa do jogo não foi feita nesta rodada.
Os arquivos pesados continuam no armazenamento compartilhado; o espelho
local existente usa links. O pico de memória, o ganho de FPS em uma mesma
cena e a estabilidade de abertura ainda não foram resolvidos.

## Abertura manual: override de Shader Model herdado do container

Na abertura manual pelo atalho `RE4`, o ambiente do PID 11650 ainda tinha
`VKD3D_SHADER_MODEL=6_6`, embora os dois atalhos já não listassem essa
variável. Ela vinha de `.container`. O código do launcher combina o
ambiente do container com o do atalho, então excluir somente a entrada
do atalho não elimina a configuração herdada.

O usuário informou que resolveu a abertura retirando o shader level.
A leitura posterior confirmou a variável ausente no container e nos dois
atalhos; o PID 18922 em execução tinha apenas `VKD3D_FEATURE_LEVEL=12_1`
entre esses dois controles. O Feature Level permanece diferente do override
de Shader Model. Não foi feita alteração adicional no aparelho depois
desse ajuste do usuário.

Tratar isso como o ajuste que resolveu a abertura relatada, sem concluir
que explique todos os casos anteriores de tela preta: houve execuções
funcionais com o override em outras rodadas, e não foi concluído um A/B
de repetição. A orientação de instalação passou a citar a remoção também
no container. A sincronização anterior dos atalhos deixou passar essa
herança e não constituiu uma correção completa.

## Fechamento de 18/10: configuração automática e entrega

O [checkpoint consolidado](quasar-045-re4-checkpoint-20261018.md) registra
os desdobramentos finais: tetos de frequência antes/depois de esfriar,
relato de input lag, VSync encontrado ligado e comparação ainda pendente,
EXIT_SELF às 17:22:17 distinto do LOW_MEMORY anterior, e configuração reduzida.

O driver R4 RE4 Auto passou em dez casos de identificação/overrides e nos
controles nativos de frente/verso e arrays compartilhados. Biblioteca
`be87bc68b1d47a0bf3510021d57161fdb3bd458b247392f4d54701bb861f9529`;
ZIP `542eb02f7e6eb1bc4a76a33bef8968dc53e1185e32a43ba75a55520fd0e546e1`.
Os contadores GPU não aumentaram, e o UUID de pipelines anterior foi preservado.
O novo binário não foi medido no jogo. O limite Mesa de 2 GiB é em disco.
Unroll 8 e FUSE fix já eram padrões; as opções FEX pertencem ao preset,
e o caminho do cache VKD3D permanece no Winlator. A importação/seleção do
preset final não foi confirmada. [Configuração](re4-auto-profile-20261018.txt).

As [evidências públicas revisadas](../../reports/validation-20261018/README.md)
preservam os hashes dos originais locais. A preferência vigente é registrar
temperaturas sem pausa automática, mantendo os controles Android/kernel intactos.
