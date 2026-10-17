# Zelda: resultados no aparelho em 17/10/2026

Os resultados abaixo descrevem os candidatos de diagnóstico anteriores à integração da
correção de frontface do Soula. VM, DCC desligado e ASTC nativo não corrigiram a
água nessas execuções. A investigação no aparelho foi pausada a pedido do usuário.

## Correção da hipótese ASTC anterior

A análise de 16/10 interpretou incorretamente `pdev->emulate_astc`. Na compilação
Android de d2a401e ele é inicializado com `true`. Assim, o suporte nativo 4×4/8×8
é complementado pela emulação Mesa dos outros formatos. O teste de capacidades
do v0.4.4 exato confirmou `textureCompressionASTC_LDR=1` e os 28 formatos com os
bits exigidos pelo Eden. Também passou o controle de ASTC 6×6 por emulação.

Portanto foi retirada a conclusão de que o suporte parcial nativo fazia o Eden
usar seu próprio decoder. As opções accelerate_astc=GPU e Uncompressed do ini
não demonstram que esse caminho estava ativo. Mudar somente ASTC para CPU no
Eden não é um controle válido dessa hipótese quando o gate de capacidades passa.

A diferença confirmada para o Jim é **nativo versus emulação dentro do driver**
nos formatos ASTC restantes. O novo modo 2 implementa esses formatos nativamente;
ele não é necessário para o feature global já anunciado na compilação Android.
A implementação passou nos testes nativos, mas o teste posterior no Zelda
continuou mostrando a água corrompida.

## Testes isolados e binários

Arquivo selecionado no Eden antes dos testes: Quasar-v0.4.4-memory-throughput.zip.
A biblioteca foi extraída desse ZIP e identificada por SHA-256
`e687d97cc03607523d3764da84ff54c2ed9117c851a608f774d3ff285c85fbe8`.
Ela não contém os marcadores do conserto VM. A biblioteca privada instalada não
pôde ter seu hash lido diretamente; o pacote selecionado e seu conteúdo foram
verificados, sem inferir identidade apenas pelo nome da versão.

| Controle de material na Xclipse 940 | Casos | Falhas |
| --- | ---: | ---: |
| Samsung stock | 2.304 | 0 |
| v0.4.4 extraído do pacote selecionado | 2.304 | 1.440 |
| Candidato novo, VM desligado | 2.304 | 1.440 |
| Mesmo candidato, VM ligado | 2.304 | 0 |
| Candidato puro d2a401e, VM ligado | 2.304 | 0 |

Os casos que falham incluem pixels descartados que ainda escrevem profundidade,
inclusive discard/demote, padrões de um pixel, alpha 0/0,5/1, pré-passe, blend,
um/dois MRTs e os quatro formatos. As 45 falhas por grupo de 72 correspondem às
linhas com profundidade e máscaras que descartam pixels. Isso reproduz e isola
o erro tratado pelo commit Makiro/Claude; não prova que ele cause a água do jogo.

ASTC: 672/672 regiões PASS no stock, 672/672 no candidato em modo parcial mais
emulação e 672/672 no modo 2 inteiramente nativo. As fixtures cobrem os 28
formatos, quatro mips, três layers, nearest/linear, upload e cópias com guardas,
usando Arm astcenc 5.7.0 como referência. Os seis contadores SGPU permaneceram
zero em todos esses testes isolados. Não são CTS nem validação ingame.

O ZIP enviado ao usuário, também copiado para Downloads do telefone, foi
`Quasar940-Zelda-VM-20261017.zip`. É byte a byte o candidato puro d2a401e,
ZIP SHA-256 `8ca2ce22baa67220bbd98bc6e0b2303df5281579009a8632e7031f12da8dfaa1`,
biblioteca SHA-256 `1e8bb22a5819a8bd3c3bc7b3b8cbb4f63fc4aaa207fa408867b50248a01e29e0`.

## Resultado no Zelda com o ZIP VM

O usuário selecionou o candidato. O ini aponta para o novo ZIP e o log registra
carregamento de `/data/data/dev.eden.eden_emulator.nightly/files/gpu_driver/vulkan.quasar.so`.
PID 25358. O jogo abriu e foi fotografado a aproximadamente 30 FPS.

O usuário relatou nova queda de FPS e que a água continua defeituosa. A captura
`fps-drop-102506/screen.png` preserva os blocos sobre a água. Entre a leitura de
referência zero e essa coleta, GHG_S e GTO_S subiram para 5; os outros quatro
contadores permaneceram zero. O log tem novas esperas gráficas de aproximadamente
cinco segundos entre 10:24:22 e 10:24:48, compatíveis com os resets/timeouts.
Não há submit/shader identificado como causador. Textos e plantas ainda não
têm novo resultado confirmado nessa execução. O conserto VM não resolveu a água.

## Controle DCC e shaders reais

Depois de o usuário confirmar que podia retomar o trecho, o Eden foi reiniciado
com o mesmo ZIP e `debug.radv_xclipse_nodcc=1`. Valor anterior: vazio. Também foi
ativado `gpu_log_shader_dumps=true` no ini, com backup byte a byte da configuração.
Não houve limpeza de cache. PID novo 8176.

Na captura `fps-drop-103001/screen.png`, os blocos continuam na água. Os contadores
ficaram em 5 resets/5 timeouts nessa janela, sem novo incremento registrado.
Isso é resultado negativo para o defeito visual com DCC desligado; não certifica
que DCC resolveu o hang. A tela também mostra 22,4 FPS, processo com 5.793 MB e
48,4 °C. As cenas, compilação e condições não foram controladas para atribuir
essas diferenças de memória/FPS/temperatura exclusivamente a DCC.

Foram preservados 537 SPIR-V reais do jogo, 10.468.908 bytes: 266 fragment,
249 vertex e 22 compute. O inventário não encontrou Float16 nem instruções de
imagem sparse. Há 68 fragment shaders com demote, 27 com gather e apenas três
com operações de subgroup. Isso reduz a prioridade de aritmética Float16 e de
sparse para esse conjunto; não exclui formatos FP16 de export nem identifica
qual shader desenha a água. Arquivos em `guest-shaders/` e análise em
`guest-spirv-inventory.json`.

## Controle ASTC nativo e estado final do diagnóstico

Após o usuário avisar que o aparelho esfriou, DCC foi restaurado ao padrão
(propriedade vazia), os dumps foram desligados e foi selecionado o candidato
ASTC completo, com `debug.radv_xclipse_native_astc=2`. Biblioteca SHA-256
`fa874ac3af2c89e396035d13814218e564c9434ffb26d5052ecf396e51d4d0a4`.
PID 20241. O usuário relatou que nada mudou. A captura das 10:47 mostra a grade
de blocos na água a 30,4 FPS; GHG_S/GTO_S ficaram em 5/5, sem novo incremento
nessa janela. Textos e plantas não tiveram resultado novo confirmado.

O Eden foi fechado. Nenhum teste ficou rodando. O último ZIP diagnóstico e a
propriedade ASTC em 2 continuam selecionados no aparelho; não houve instalação
ou teste da versão mesclada. O probe textureGather foi compilado para Windows
e Android com `-Werror`, mas não foi executado em GPU durante esta investigação.

## Integração solicitada em 17/10

O usuário pediu para mesclar a branch do Soula, preservando sua correção.
A referência é `origin/quasar-gowr-beard-frontface`, commit
`8765930f7e34055d72a4008a1ac2973469f266f9`. Ela faz
`FRONT_FACE_ALL_BITS=0` por padrão e desabilita POPS na Xclipse 940 por padrão.
Os resultados de frontface, regressão e God of War Ragnarök dessa branch
permanecem atribuídos ao autor e ao aparelho SM-S721B; não são testes novos
realizados nesta integração.

O ASTC completo continua opcional (modo 2); o modo padrão 1 preserva o caminho
anterior. O perfil `zelda-native-astc-20261016/source.json` é a identidade
histórica do candidato testado antes da mesclagem. O perfil padrão
`vendored-mesa-memory-throughput-20261016/source.json` identifica a árvore
integrada. As alterações de desempenho que já estavam pendentes na main são
trabalho separado e foram preservadas sem incluí-las nesta integração.

Resumo público dos testes anteriores:
`data/devices/SM-S926B/2026-10-17-zelda-materials/test-summary.json`.
Capturas, configurações completas, dumps e logs brutos permanecem locais.

## Bugreport recuperado e energia

O ZIP deixado no aparelho em 16/10 está incompleto e não é um ZIP válido. Foram
recuperados o temporário de 78.527.308 bytes, o board dump e o log de dumpstate.
O temporário contém uma seção de kernel, preservada em `recovered-bugreport/kernel-log.txt`,
mas essa seção é posterior ao hang e não identifica seu job. Ela mostra
SMPL_WARN do PMIC e limitação de frequências. Com a bateria então em 3% e o boot
atual indicando `shutdown,lpm`, isso reforça a interpretação de problema de
energia no desligamento, sem ligar esses sinais automaticamente ao hang anterior.

Os resultados completos e hashes estão em `test-summary.json`, `selected-driver.json`,
`recovery-summary.json` e nas pastas individuais das execuções. O código novo e
os candidatos permanecem na worktree isolada. As alterações de desempenho
preexistentes na árvore principal não foram modificadas.


Registro completo desta rodada: `C:/Users/usuario/Documents/Quasar/artifacts/zelda-adb-20261017/`.

Validação da integração: identidade dos 13.012 inputs PASS, política de GPU
host PASS, três probes Android compilados com `-Werror`, driver Android
AArch64 compilado e linkado em 865 etapas. Nenhum teste novo no aparelho.
Detalhes: `data/devices/SM-S926B/2026-10-17-zelda-materials/merge-validation.json`.
