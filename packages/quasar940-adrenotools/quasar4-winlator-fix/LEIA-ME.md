# Quasar 4: correção da ponte Winlator

Pacote experimental para Xclipse 940, Android arm64/API 34 e Winlator
7.1.4x-cmod (com.winlator.vanilla), Wine 10-arm64ec-0.

Inclui as quatro extensões privadas:
- VK_QUASAR_performance_hints
- VK_QUASAR_execution_hints
- VK_QUASAR_frame_control
- VK_QUASAR_performance_telemetry

O driver já implementava as quatro. Esta revisão acrescenta o suporte ao
Wrapper (enumeração, features e funções) e a ponte Wine gerada com seus
conversores de handles/pNext e dez funções privadas. O Wrapper também preserva
a rejeição de features inválidas, sem recriar o device descartando o pedido.

## Instalar

1. Importe Quasar-v0.2.6-quasar4-AdrenoTools.zip no gerenciador AdrenoTools do
   Winlator. Esse ZIP contém somente meta.json e vulkan.quasar.so na raiz.
2. Extraia Quasar4-Winlator-integration.zip no computador. Feche o contêiner/jogos, conecte o celular por
   USB com depuração autorizada e execute INSTALAR-WINLATOR.ps1 pelo PowerShell.
   O script altera o Wrapper e a ponte Wine do alvo acima, conferindo os hashes
   originais e criando backup antes de alterar qualquer arquivo.
3. Abra novamente o contêiner e confira as extensões de DEVICE no VulkanCapsViewer.

Somente importar o ZIP como driver NÃO atualiza o Wrapper nem o Wine.
O instalador recusa versões com binários diferentes; não é um pacote universal.
O Wrapper experimental ativa o gate do ICD no processo, respeitando um valor
explícito RADV_QUASAR_EXPERIMENTAL_EXTENSIONS=0.

## Reverter

O instalador mostra a pasta de backup no celular. Execute:
adb shell run-as com.winlator.vanilla sh PASTA_DO_BACKUP/restaurar.sh
Feche o contêiner antes de reverter e selecione novamente o driver anterior.

## O que foi validado

ICD e Wrapper no SM-S926B: as quatro anunciadas, features, dez chamadas,
lifecycle/gating, ADPF e GPU fill/readback passaram; zero erros de dados e
guardas, contadores de falha GPU estáveis. O Wrapper deste ZIP é exatamente
o binário testado (SHA256 em artifact.json).

Wine: enumeração e dez chamadas privadas passaram em programa Windows ARM64EC
dentro do Winlator. Na mesma configuração controlada, a lista anterior de 197
extensões permaneceu inteira e passou a 201, acrescentando somente as quatro.
A contagem total no VulkanCapsViewer pode variar com driver, layers e contêiner.
O módulo Vulkan usa o fonte Proton 10 compatível com a interface win32u v35,
preservando os recursos de interop e os dois nomes auxiliares Wine de VR.
A DLL PE e o módulo Unix precisam ser atualizados juntos. A configuração de
teste desativa layers/BCn; os jogos e o desempenho não foram medidos.

ABI privada v1, sem registro Khronos/CTS. Não há ganho de FPS garantido,
controle direto de frequência ou integração automática do Eden. Um emulador
precisa integrar as chamadas. Limites térmicos e políticas do Android prevalecem.

## Fontes e licenças

Fontes alterados e scripts estão em source/. Wine: LGPL-2.1-ou-posterior;
COPYING.WINE.LIB acompanha o pacote. Base Wine 10.0:
https://github.com/wine-mirror/wine/tree/wine-10.0
Módulo Vulkan Proton 10:
https://github.com/ValveSoftware/wine/tree/3e255b997c306b83745193775bc8e1ef96a00ca7/dlls/winevulkan
Wrapper: commit b8663654f7eacad900d2a23958422c64878fdf79:
https://github.com/leegao/gamenative-wrapper/tree/b8663654f7eacad900d2a23958422c64878fdf79
Os fontes/patches do ICD e suas licenças estão incluídos em source/driver/.
Não foram incluídas bibliotecas privadas do Android, APK ou bibliotecas de
terceiros extraídas do celular. A compilação usa as dependências do alvo.
