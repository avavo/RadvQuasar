# Quasar v0.4.9Y — revisão dos relatórios de GTA V / Fuzzy

## Candidato v0.4.9AA GTA Test

Os relatórios de 09:11:33, 09:11:41 e 09:11:57 mostram dois crashes nativos
com sinal 5 e um crash Java no Fuzzy 1.61.1, SM-S926B. Todos têm PSS/RSS
registrados como zero e falha de `logcat` com `unexpected argument '-d'`.
Faltam a pilha nativa, a exceção Java e a identificação do ICD. Os relatos
não estabelecem uma causa comum nem confirmam falta de memória.

O candidato `dist/RADV_QUASAR_v0.4.9AA_GTA_TEST.zip` mantém a preferência
de VA do Cyber Test na Xclipse 940. Para a 940, deixa de aplicar por padrão
o teto adicional de alocação e a redistribuição de orçamento do Quasar.
O relatório de orçamento normal do RADV e os erros reais do kernel continuam
ativos. A política anterior pode ser reativada com `QUASAR_MEMORY_LIMITS=1`
ou `debug.quasar_memory_limits=1`. A retenção limitada de buffers e a limpeza
sob pressão continuam ativas. As outras GPUs preservam sua política anterior.

O build ARM64 e os testes de host de opções, memória e pool passaram. A causa
do crash segue desconhecida e a execução do GTA com AA ainda precisa ser
validada no aparelho. Retirar o teto adicional pode aumentar a pressão de
memória em cargas pesadas.

## Atualização de 15/12 às 08:51

O relatório `GameCrash-20261215-085157.txt` informa sinal 5 no processo
`com.thegwchr.fuzzy:game`, Fuzzy 1.61.1, SM-S926B. PSS e RSS constam como
0 MB e as duas seções de logcat contêm apenas `unexpected argument '-d'`.
O relatório não identifica o driver carregado, a thread ou a pilha nativa.
O sinal pode corresponder a uma interrupção deliberada, incluindo uma
asserção, mas a origem permanece desconhecida. Não há evidência de falta de
memória neste relatório.

Se o aparelho ainda estiver com os buffers da falha, o coletor aceita
`--snapshot` para salvar os registros existentes sem repetir o crash.
Se os registros já tiverem sido sobrescritos, use a coleta contínua descrita
abaixo e reproduza o problema. Revise os arquivos antes de compartilhá-los.

## Evidências recebidas

- 14/12, 19:25:40, SM-S721B (s5e9945), Fuzzy 1.73.0. O relatório indica
  encerramento por baixa memória. RSS informado de 570 MB. O trecho de log do
  processo está vazio e não há medição de memória da GPU.
- 15/12, 07:57:35, SM-S926B (s5e9945), Fuzzy 1.61.1. O relatório indica sinal 5
  (SIGTRAP), RSS de 1.400 MB. As duas seções de log contêm erro do comando
  logcat. O backtrace e a origem do sinal estão ausentes.

Os relatos vieram de aparelhos e versões diferentes. Os arquivos não identificam
qual biblioteca Vulkan foi carregada nem estabelecem que o Quasar causou as
falhas. A causa de cada encerramento permanece aberta.

## Alterações na Y

A partir da X, corrigimos a emissão de orçamento zero para heaps válidos sob
pressão extrema. A extensão Vulkan exige orçamento diferente de zero para cada
heap anunciado. O piso de 1 byte preserva uma indicação conservadora quando
não há folga estimada. A mudança afeta o orçamento informado pela política
Xclipse 940 e não muda a alocação efetiva nem o limite de rejeição existente.

Rejeições pelo guard de memória agora registram tamanho solicitado, GTT local
e global e memória disponível, com limitação da frequência dos registros.
As prévias RAM Adaptive e RAM Recycling continuam desativadas.

## Coleta de uma nova reprodução

O coletor local pode ser executado com um aparelho autorizado no ADB.

```powershell
py -3 quasar/scripts/capture-fuzzy-crash.py --seconds 120 --output dist/fuzzy-capture-01
```

Abra o jogo durante a coleta. O script registra buffers main, system e crash,
amostras de memória e PSI, e informações de saída do processo. O conteúdo pode
incluir dados privados de outros aplicativos. Revise antes de compartilhar.
O script não limpa logs nem altera o aparelho ou as configurações do jogo.

## Verificação

Build Android ARM64 release ThinLTO e testes de host de memória, sincronização,
descritores e coletor passaram. O ZIP foi reaberto e seu CRC e SHA-256 foram
conferidos. Não havia dispositivo ADB conectado nesta revisão. A execução de
GTA V e a resolução dos crashes seguem pendentes.

Referências [Vulkan memory budget](https://docs.vulkan.org/refpages/latest/refpages/source/VkPhysicalDeviceMemoryBudgetPropertiesEXT.html)
e [Android logcat](https://developer.android.com/tools/logcat).
