# RE2 DX11/DX12 — decoder interno e investigação de RAM/FPS

2026-10-10, SM-S926B / Xclipse 940, Winlator vanilla, Wine 10 arm64ec,
FEX 2609. **RAM/FPS melhoraram segundo o usuário na r5, mas continuam
pendentes de otimização. Há defeitos visuais remanescentes.** Não declarar
estabilidade longa nem correção visual completa.

## Resultado no jogo

| Teste | Resultado |
| --- | --- |
| r2 + camada BCn antiga, DXVK 2.7.1 | Menu com listras/corrompido |
| r3 interno, DXVK 2.7.1 | Usuário confirmou inicialmente “bcn perfeito”; Android encerrou a sessão por LOW_MEMORY |
| r3 + orçamento DXVK de 3 GB | Alocações chegaram a 7 GB, swap forte e FPS baixo; configuração retirada |
| r4 ASTC BC7 | Usuário relatou RAM alta, cabelo/roupa ruins, quedas de FPS; sem crash observado nessa sessão |
| r4 ASTC + CBFLUSH=meta | Partida alcançada; melhoria de desempenho isolada não demonstrada |
| DX12 com r2/camada antiga | Imagem branca/listrada; ambiente e hashes mostram que ASTC não vazou do atalho DX11 |
| DX12 r3 interno sem ASTC | Partida alcançada; cabelo/roupa ainda ruins, áudio ruim, FPS baixo e RAM alta segundo usuário |
| Proprietário Samsung + Wrapper software | Usuário: imagem/áudio melhores, FPS maior e mais estável, RAM melhor |
| r5 ASTC + TSO escalar ligado, vetor/memcpy desligados, DXVK 2.7.1 | Usuário: RAM e FPS melhoraram; erros BCn ainda presentes |

O usuário pediu para recolocar ASTC após os defeitos de cabelo/roupa
também ocorrerem na r3 sem ASTC. Logo, atribuir todos esses defeitos ao
encoder ASTC não é sustentado. O encoder continua sendo uma aproximação
com perdas e não reproduz todas as partições BC7.

A comparação com o proprietário mudou mais que o driver: Container-2,
DXVK 1.10.3, TSO vetor/memcpy desligados, Wrapper software, outras opções
gráficas. O usuário exige manter **DXVK 2.7.1 no Quasar**, pois o
proprietário não abre nas versões novas. Container-2 foi preservado.

Na r5, o preset gráfico alterado pelo usuário foi preservado; o atalho
DX11 continua no Container-1 com DXVK 2.7.1. Somente esse atalho desliga
TSO vetor/memcpy. DX12 conserva as três opções TSO ligadas do contêiner.

## Diagnóstico de memória

O encerramento da r3 consta em `raw/attempt02/exit-info.txt` como
`LOW_MEMORY`, foreground. Encerramentos `force-stop` do agente não contam
como crash. O limite `dxvk.maxMemoryBudget` não impediu alocações acima
do orçamento; o teste foi revertido.

O patch 0049 acrescenta coleta opt-in de criação/destruição de imagens e
alocações/liberações, sem instrumentar shaders nem draws. A primeira
versão por logcat perdeu eventos e não é usada para totais. A versão
por arquivo teve **408 criações / 408 destruições**, sem incluir as
816 imagens temporárias de consultas maintenance4, no controle.

Na [primeira coleta da partida r5](raw/r5-census-first.json):

- 2.510 imagens vivas, requisitos lógicos somados ~5,11 GB.
- Alocações Vulkan vivas ~5,86 GB; pico ~5,93 GB.
- BC7 UNORM + sRGB ~2,97 GB: ~1,49 GB de blocos originais e ~1,49 GB ASTC.
- D32_FLOAT ~1,10 GB, sobretudo **duas imagens 2048×2048×32 camadas**.
- BC6H ~277 MB; o plano HDR RGBA16F foi preservado.
- Kernel SGPU no instante seguinte: ~5,88 GB do processo; VmSwap ~1,35 GB.

Requisitos de imagem são recursos lógicos, não uma medição direta de RAM
física: aliases e imagens sem memória vinculada podem alterar a relação.
As alocações e o contador do kernel são medidas distintas registradas
separadamente. O parser não encontrou eventos ausentes nessa coleta.

O preset da coleta acima tinha `PCShadowQuality=4`. O usuário escolheu
**preservar as sombras**; o agente não reduziu qualidade/cache/resolução.
Depois, o usuário baixou os gráficos manualmente e relatou que a RAM
diminuiu, mas o FPS não mudou. Não atribuir essa redução de RAM ao modo 2
ou à r6; o novo preset não foi coletado nesta etapa sem ADB.

## Validação de componentes

- r3: 48/48 casos BC4–BC7 core/KHR passaram, além de 18 casos BC1–BC3
  UNORM. Doze controles sRGB BC1/BC3 diferem até 4 unidades do oráculo
  CPU; não relaxar tolerância nem rotulá-los PASS.
- r3: **408/408** consultas de memória compatíveis, sem submit GPU.
- r4: controles BC3/BC4/BC5/BC6H 20/20 passaram; dez casos BC7 ASTC
  diferem do oráculo BC7 (compressão com perdas). Guards íntegros.
- ASTC nativo: quatro controles contra decoder independente Arm,
  UNORM e perfil sRGB correto, passaram sem ampliar tolerância.
- r5 final: **408/408** consultas compatíveis com ASTC opt-in; coleta
  por arquivo sem perdas nos 408 pares de imagens.
- Replay 0047 → 0048 → 0049: três patches / quinze arquivos, conteúdo
  normalizado para LF igual ao fonte compilado.

Não converter esses controles em PASS de qualidade/estabilidade do jogo.

## Redução de esperas (em teste)

Mesmo ICD r5, `CBFLUSH=meta`, BC7 ASTC ligado; comparação de
`RADV_XCLIPSE_HANG_WA=1` com `=2`:

| Controle, 256 draws | Modo 1 | Modo 2 |
| --- | --- | --- |
| BC4 | 1,432 ms | 0,435 ms |
| BC5 | 1,431 ms | 0,432 ms |

Quatro casos exatos com guards íntegros. O readback BC7 ASTC foi
byte-exato entre os dois modos (ambos com perdas frente ao BC7 original).
Os seis contadores SGPU não mudaram. São sondas, não ganho percentual
de FPS. Modo 2 mantém drenos antes de flushes CB/DB, com a correção PWS
do 0035; o padrão do driver continua modo 1. O atalho DX11 foi gravado com
modo 2, mas **o ambiente da sessão `r5-mode2-start` ainda estava no modo 1**
e no caminho antigo de trace. O launcher abriu com a configuração antiga;
esse teste não valida o modo 2 na partida. DX12 conserva modo 1.

## Cache persistente

Ambiente real: `MESA_SHADER_CACHE_DISABLE=false`, limite `512MB`.
O contêiner tem ~251 MiB em `.cache/mesa_shader_cache` e ~2,8 MiB em
`.cache/radv_builtin_shaders`. O patch 0037 escolhe HOME/.cache
persistente em vez de TMPDIR, que o launcher recria. A pasta e as
entradas foram verificadas no aparelho; taxas de hit por sessão ainda
não foram medidas. Mudanças de build/opções podem separar entradas.

Foi encontrado um defeito adicional: `RADV_XCLIPSE_MEMORY_TRACE` e o nome
do arquivo de trace entravam no hash de identidade. O 0050 exclui essas
opções sem efeito no shader. Uma mudança de build continua separando
entradas por segurança; não carregar binários r5 forçando sua UUID na r6.

## r6 preparada sem ADB

O usuário relatou que a sombra aparece ao pausar a cutscene e some ao
despausar, e informou que retiraria o ADB para continuar o trabalho pelo código.
R6 compilada e empacotada inicialmente sem o ADB. Foi instalada e
testada após reconectar; os resultados adicionais estão abaixo:

- Cache: 23 controles do filtro C real passaram, incluindo nomes parecidos
  que devem continuar influenciando a chave e opções ASTC/layout.
- Estado raster: o binning escrevia `0x03e00000` em um terceiro registrador
  que não era de binning, sem atualizar o cache. Agora atualiza o cache e
  marca MSAA/raster para restauração no mesmo draw. Quatro controles do
  código real extraído passaram. Causalidade com a cutscene ainda aberta.
- Profundidade opt-in: flush completo DB/HTILE no ponto de barreira,
  preservando os drenos e PWS. Dois controles de ordem de eventos passaram
  e o caminho antigo continuou igual; comportamento GPU não validado.
- BC7/ASTC compacto opt-in: Addrlib nativo no PC reproduziu exatamente
  os requisitos originais de 1.817 planos BCn da coleta. Para 1.717 imagens
  BC7/ASTC, os dois planos compactos mudam os requisitos de 2.972.655.616
  para 2.879.381.504 bytes (~89 MiB a menos), incluindo alinhamento entre
  planos. Sem redução de resolução, mipmaps ou alteração dos blocos.
  Não equivale a economia garantida de RAM física ou melhoria de FPS.
- Replay 0047–0053: sete patches/dezoito arquivos iguais ao fonte compilado.

[Pacote e próximos controles](../../../../packages/quasar940-adrenotools/reengine-fix-r6/README.md).
Após reconectar, os controles GPU de cópias/arrays/mips com o layout
compacto passaram na comparação byte-exata entre layouts. Ainda faltam
profundidade/cutscene em movimento, cache quente do RE2 em duas
aberturas e medição de FPS/RAM no mesmo preset e temperatura.

## r6 no aparelho: primeira partida em modo 2

A instalação conferiu o SHA256. As sondas `raw/quasar-re2-r6-controls`
verificaram 408 consultas core/KHR em cada layout; tamanhos iguais nessa
suíte quadrada com até dois mipmaps, alinhamento compacto ativo.
Treze controles de texturas/readback produziram bytes idênticos entre
layouts, guards íntegros, sem alteração dos contadores SGPU. O encoder
ASTC conserva as perdas já conhecidas frente ao BC7 original. Dois
processos novos reutilizaram shaders do cache persistente.

O novo atalho `RE2 DX11 r6` foi preparado em modo 1. A primeira execução
`baseline-start` carregou esse perfil, mas terminou antes de medir a
partida (Android registrou EXIT_SELF, não LMK). Depois o usuário reabriu
o atalho original com r5/mode 2 (`baseline-current`), selecionou a r6
nele e voltou a abrir. **Os nomes baseline das pastas seguintes não
indicam modo 1**: verificar os ambientes, não deduzir pelo nome.

Em `baseline-menu` e `mode2-observe`, o processo `8250` carregou
**r6 + DXVK 2.7.1 + ASTC=1 + CBFLUSH=meta + HANG_WA=2**, FEX scalar TSO
ligado/vector e memcpy desligados, **compact/depth desligados**. O trace
antigo r5 continuava ativo; não interpretar o arquivo acumulado como
censo da sessão atual. As opções gráficas do INI permaneceram iguais;
a única mudança foi `MainMenu=True` para `False` ao entrar na partida.

A captura `r6-mode2-observe.png` durante a partida marcou ~44 FPS e
8,49GB de RAM total do Android; DXVK 2.744MiB alocados/2.554MiB usados,
contador GPU do processo 2.914.357.248 bytes, RSS ~1,56GiB e VmSwap zero,
GPU 500MHz/teto 800MHz. Não é comparação pareada com a r5.

O usuário relatou **FPS melhor, RAM pior e controles sem responder**, e
informou que reiniciaria o celular. As operações ADB foram interrompidas.
Não atribuir a falha de entrada ao driver sem diagnosticar o perfil e o
vínculo do controle. Não afirmar correção da sombra. Retomar após a
reconexão com entrada, modo 1/2 e layout compacto isolados; retirar trace
da configuração final, sem reduzir sombras ou apagar cache.

## Entrada corrigida e retomada DX12

Após o reinício, o Android reconhecia o controle físico. O arquivo de
eventos do fakeinput cresceu durante os comandos do usuário e o processo
winedevice acompanhou a posição de leitura. O atalho DX11 sobrescrevia
a configuração de entrada com `inputType=0` e `exclusiveXInput=1`; os
quatro joysticks estavam desabilitados no registro Wine. A alteração
para `inputType=12`, `exclusiveXInput=0` e `disableXinput=false`, seguida
de nova abertura, resolveu a entrada segundo o usuário, sem trocar o
ICD. Ele relatou FPS de aproximadamente 20 para 30. A melhoria de RAM
naquela mensagem era uma hipótese do usuário, não uma medição confirmada.

O usuário confirmou que as sombras ainda apareciam e desapareciam com
a r6 em modo 2 e profundidade padrão. O reparo de estado raster 0051
não resolveu sozinho esse defeito. Os controles GPU posteriores de
profundidade (`raw/quasar-re2-r6-depth-controls`) executaram quatro
cenas com DEPTH_SYNC 0/1: dez readbacks idênticos, sem novos contadores
SGPU. São cenas pequenas; não validam a cutscene em movimento.

O usuário então pediu DX12 e relatou congelamento em Now Loading. Quando
começou a nova coleta, a sessão 5813 já havia sido fechada: o Android
registrou USER REQUESTED / REMOVE TASK, e não LOW_MEMORY. O log vkd3d
preservado não mostrou erro de heap ou device lost; a causa do congelamento
não foi identificada com esse processo já encerrado.

O atalho DX12 foi localizado pelo caminho do executável após o usuário
renomear seus atalhos. Foi feito backup antes de aplicar entrada 12/0,
desligar o trace e ativar DEPTH_SYNC=1. HANG_WA=1, COMPACT=0 e as três
opções TSO=1 foram preservadas. A reabertura direta pelo intent do
launcher carregou r6 no processo 11841; o ambiente real confirmou todas
essas opções. O vkd3d reutilizou o cache persistente, mesclando 5.813
entradas existentes com 31 novas em cerca de 79 ms.

A nova abertura passou por Now Loading (captura em 90%) e chegou à
partida: `raw/quasar-r6-dx12-depth1-loading-later.png` marcou ~35 FPS
e 9,30 GB de RAM total Android. O processo tinha RSS 2.170.556 KiB,
VmSwap zero; status térmico 4, superfície ~47–48 °C, GPU 450 MHz e
teto 700 MHz. Essa captura não mede ganho pareado, redução de RAM ou
correção da sombra. Profundidade, entrada e trace mudaram na mesma
reabertura: não atribuir a passagem do loading a uma delas isoladamente.
O usuário confirmou posteriormente que as sombras continuavam defeituosas
também nessa execução com DEPTH_SYNC=1. A repetição controlada de abertura
permanece pendente.

## Áudio DX12 e retorno ao DX11

O áudio DX12 foi descrito como lento/distorcido. A thread AK::EventManage
consumia cerca de 96–100% de um núcleo. A inspeção PulseAudio encontrou
sink a 44,1 kHz e stream do jogo a 48 kHz. O teste temporário com segundo
sink a 48 kHz, movendo somente o stream do RE2, não melhorou o áudio
segundo o usuário. O sink temporário deixou de existir ao reiniciar o
servidor nas aberturas seguintes; nenhuma biblioteca PulseAudio foi
substituída.

No mesmo ICD r6, desligar apenas FEX_MEMCPYSETTSOENABLED mantendo vector
e scalar TSO ligados também não resolveu. Desligar depois vector TSO,
conservando scalar TSO ligado, recebeu confirmação do usuário: áudio
arrumado. As amostras posteriores da thread AK::EventManage ficaram em
aproximadamente 3,7–5% de um núcleo. Esse teste corresponde ao perfil
Intermediário com sobrescritas explícitas 1/0/0, e não ao Performance,
que também desliga scalar TSO. Não atribuir a correção ao ICD ou a 48 kHz.

Na volta ao DX11, houve captura com compilação ativa e FPS baixo, seguida
de amostras com os dez workers do DXVK ociosos. O aparelho continuava
sob limitação térmica, com teto GPU de 400/315 MHz. Os pontos de câmera
e temperatura não equivalem aos do DX12. Não concluir que todo o FPS
baixo era compilação ou que um renderer é sempre mais rápido.

Após o usuário fechar para esfriar e abrir novamente, o processo iniciado
antes da edição do atalho ainda usava DEPTH_SYNC=1. Foi encerrado pelo
assistente para aplicar DEPTH_SYNC=0; o usuário apontou que já jogava a
30 FPS com quedas na compilação. Esse reinício foi desnecessário e foi
reconhecido. A coleta seguinte confirmou r6/FEX 1/0/0/HANG_WA=2/depth=0/
compact=0 no processo 19925. Nenhum ganho foi deduzido da captura do menu.

## Compilação: teste preparado para mais tarde

O usuário fechou novamente para esfriar e pediu análise dos logs. O ADB
estava desconectado e ele optou por testar mais tarde. Os logs DXVK 2.7.1
confirmam GPL e **10 threads de compilação**. O fonte dessa versão usa
todos os núcleos disponíveis por padrão; o patch GPLAsync 2.7.1-1 não
altera essa seleção. O state cache antigo foi removido nessa família;
o caminho persistente do Mesa permanece distinto e ativo.

Foi preparado `raw/select-dx11-compiler-threads.sh` para adicionar somente
`DXVK_CONFIG=dxvk.numCompilerThreads=4` ao atalho DX11. Não foi aplicado
ao aparelho nem medido. O script faz backup, preserva outras opções e
recusa operar se o RE2 estiver aberto; não lança ou encerra processos.
Reduzir a concorrência pode aliviar picos de CPU/memória temporária,
mas também prolongar a fila e a espera por shaders urgentes.

O cache Mesa ocupava 405.428 KiB (~396 MiB) e tinha limite de 512MB. Não
foi aumentada a capacidade sem evidência de descarte. Ainda falta medir
a taxa de acerto dos pipelines reais e frametimes em duas passagens/
aberturas com mesmo build, cena e temperatura. GPL Auto e Async desligado
foram preservados. [Análise e fontes](../../../../packages/quasar940-adrenotools/reengine-fix-r6/COMPILATION.md).

### 4 threads promovidas a padrão

O usuário informou que aplicou o ajuste, funcionou e pediu para mantê-lo
como padrão. `DXVK_CONFIG=dxvk.numCompilerThreads=4` passou a fazer parte
da configuração documentada do RE2 DX11; o seletor de compilação usa 4
por padrão e o seletor depth/compact preserva esse valor. A validação é
relatada pelo usuário, sem nova coleta ADB ou quantificação de ganho.
Nenhuma alteração foi aplicada pelo assistente no aparelho desconectado,
e nenhum processo foi iniciado ou encerrado. O ICD e o ZIP não mudaram.

## Reconexão: quatro workers, descritores e quedas periódicas

A coleta `fps4-baseline-20261010` encontrou a opção global
`dxvk.numCompilerTheads=4`, ignorada por erro de grafia. O atalho DX11
não tinha `DXVK_CONFIG`. A correção foi salva somente nesse atalho;
PID 4035 e sessões posteriores confirmaram `numCompilerThreads=4` e
quatro workers NI=6. Capturas de rua a 23,2 FPS com compilação e de outro
corredor a 32,4 FPS não permitem atribuir ganho de FPS ao ajuste.

O teste de descritores usou a r6 e o loader/Wrapper reais em seis controles
GPU: sets/buffer × SSBO64/imagem1/imagem64, todos PASS, sem bytes errados
ou corrupção dos guards e sem incremento de erros SGPU. O fonte da sonda
foi ampliado para `loader:<biblioteca>`; compilação com avisos como erros
passou. Não é benchmark nem validação de todas as cenas do jogo.

`dxvk.enableDescriptorBuffer=True` foi salvo para abertura manual. O log
confirmou a extensão, heaps 32 KiB/8 MiB e quatro compiladores. Quando o
RE2 já estava fechado na coleta, o usuário confirmou que o fechou;
não atribuir crash. Relatou compilação periódica, inclusive parado.

PID 16553 foi encontrado aberto novamente, mantendo descritores ativos.
Dois samplers passivos tiveram 30 amostras cada, zero incremento de CPU
nos quatro workers e cache estável em 426.408 KiB (~416 MiB). A primeira
janela não tem timestamps porque `/proc/uptime` é negado ao UID; a segunda
foi corrigida e durou 35,45 s. O swap cresceu de 310.608 para 436.672 KiB
e o RSS caiu de 1.452.024 para 1.319.500 KiB, sem major faults nas threads
comuns. Não concluir economia de memória com base só no RSS. Status
térmico 2, superfície ~42,5–43 °C, clocks GPU variáveis; SGPU sem erros.

A captura final mostra ~9–10 FPS, em outra câmera da escada do RPD e
posterior à janela, sem aviso de compilação. Não é medição pareada nem
prova da causa, mas compilação custosa não foi observada nos intervalos.
Descritores foram devolvidos a Auto por falta de ganho demonstrado;
GPL ficou Auto, quatro threads preservadas. HUD `pipelines` foi adicionado.
O processo aberto continuou com True: nenhum jogo foi lançado ou fechado
pelo assistente. O usuário confirmou que fechou e vai reabrir manualmente.
Naquele ponto, o controle dependia da nova abertura manual.

Atualização: abertura manual PID 22424 confirmou `descriptorBuffer=0`
e quatro workers. Em 36,13 s, os workers continuaram sem CPU e o cache
ficou em 426.424 KiB; RSS ~1,67 GiB e swap zero. As capturas de câmeras
distintas mostram 21,4 e 28,3 FPS, mantendo contadores 150/2.675. O usuário
relatou nenhuma diferença. Não atribuir ganho de FPS/RAM ao retorno a
Auto; a idade dos processos, as câmeras e a temperatura diferem.

Perfetto completo de 14,98 s, sem erros de importação: GPU 315–600 MHz,
média ponderada 491 MHz, superfície 47,3 °C e status térmico 4. O frontend
apresentou 392 intervalos, média 37,92 ms, máximo 49,60 ms; o pico longo
relatado não foi reproduzido. Os principais workers já usam quase só
CPU 4–8, portanto afinidade não foi alterada. O primeiro ring buffer
reteve apenas 6,86 s; a segunda captura retém o intervalo completo.
Simpleperf falhou antes de amostrar, sem perfil válido. Queries e dados
foram analisados localmente; não são benchmark pareado do executável.
A limitação térmica contribui ao FPS da sessão; repetir a reprodução
frio antes de concluir outra mudança. Ainda não há ganho comprovado
para 40 FPS ou redução de RAM. Driver, ZIP e bibliotecas do Winlator
continuam iguais; somente o atalho DX11 foi configurado.

O modo GPL=True foi preparado como diagnóstico opcional, **não aplicado**:
ele evita variantes otimizadas, com possível perda de desempenho de GPU.
O aviso do HUD conta tarefas pendentes, podendo incluir hits do cache;
não é medidor direto de tempo de compilação. Não aumentar/limpar cache
ou alterar a identidade do driver com opções de diagnóstico.

Para contêineres novos, BCn está no ICD; selecionar r6/Wrapper e configurar
`DISABLE_BCN_COMPUTE=1 WRAPPER_EMULATE_BCN=0`. BC7 ASTC é opcional via
`RADV_XCLIPSE_BC7_ASTC=1`. Isso dispensa trocar arquivos do Winlator, mas
importar o ZIP não aplica automaticamente as variáveis. Contêiner novo
não foi criado/testado nesta coleta.

## Temperatura e desempenho — sessões anteriores

Foi medido status térmico Android 4, superfície ~46–47 °C. O teto da GPU
caiu de 1095 para 600 e finalmente 252 MHz ao longo das sessões. Câmeras,
presets, compilação e temperatura diferiram. Não apresentar as capturas
isoladas como benchmark pareado nem desativar proteção térmica.

## Integridade

| Build | SHA256 do ICD |
| --- | --- |
| r2 | `4333aab7aa648c0e47040dca9b37eb3f036d41e7b344e3abe6f7ac683d060128` |
| r3 interno | `c09ba0de9526a2496419089b6cb19d72771ffec55e6ecdba313066f2e17cdbdc` |
| r4 ASTC | `8b9f8457f06b2fe20cccb75d4038d8bd6bcd929e40dfda37a9384decf00056e4` |
| r5 final, coleta por arquivo | `ad67c37623f375f1a1199b06d9dec4083350afcf5e9a600b590e703b44d082a1` |
| r6 cache/estado + opções depth/compact, primeira partida modo 2 | `170171d90b260d3942a2e4c5d4d0374f4217ceb74ac68fea9bb4a7be02c81c8e` |

`libbcn_layer.so` permaneceu original, SHA256
`6ab820187c44b766224529b96f42198dd8db8c14a6fbe36cc11db9f953ef3d9e`.
A decodificação distribuível está no ICD. Não houve substituição de
bibliotecas do launcher. Configurações de execução são documentadas
separadamente da correção do driver.
