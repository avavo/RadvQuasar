# Faux — primeira rodada interrompida, 15/10/2026

A v0.3.4 passou em 51 de 51 verificações na tela observada pelo usuário. O benchmark foi marcado como inválido: `oit_linked_lists` registrou duas de três rodadas e uma cena apresentou variação superior a 15%. A média exibida de 5,58 ms não deve ser usada como comparação válida de desempenho.

O [diagnóstico derivado](public/diagnosis.json) registra a sequência comprovada no log Android:

| Horário de Brasília | Evento |
| --- | --- |
| 08:33:20.046 | O processo nativo inicia o benchmark OIT, com 30 frames de aquecimento |
| 08:33:21.664 | O launcher registra `SESSION_PART done=1`, com apenas dois segundos de sessão |
| 08:33:21.665 | O launcher envia SIGKILL, sinal 9, ao processo nativo |
| 08:33:21.708 | O Zygote confirma a morte do processo por esse sinal |
| 08:33:21.840 | Um novo processo inicia Subpasses; o resultado da rodada OIT anterior está ausente |

Isso identifica o agente que interrompe a rodada, mas não a decisão interna que provoca o encerramento. Não foi localizado o código-fonte desse controle. A ausência de crash da GPU nesse intervalo não prova que todas as interações do driver estão corretas. A segunda sessão inválida também contém uma remoção de tarefa que encerrou o launcher; esse evento não deve ser confundido com o SIGKILL da primeira sessão.

Os registros integrais, screenshot e log nativo permanecem locais em `raw/`, ignorados pelo Git. A publicação substitui PIDs por papéis e preserva hashes dos originais. Nenhum APK foi instalado, nenhuma interface foi operada e nenhum parâmetro do app foi alterado pelo agente. O APK instalado foi apenas copiado para inspeção local; não foi modificado.

O usuário confirmou que o app deve permanecer sem alterações. Portanto, o controle de rodadas e a biblioteca v0.3.4 não foram modificados. A equivalência e os testes nativos da versão continuam documentados em [CPU map](../2026-10-15-cpu-map/README.md).

## Gatilho localizado e contorno verificado

A inspeção estática de uma cópia local do APK localizou o fluxo: o launcher é recriado na mudança de orientação; `onResume` agenda o avanço da sessão após 1.500 ms. Esse avanço coleta a cena ainda iniciada, marca a etapa encerrada e inicia o próximo processo. Ao iniciar outro processo, o launcher mata o `:run` anterior. Os horários de recriação e retomada no log correspondem ao encerramento prematuro observado. O APK instalado não foi alterado nem substituído.

A orientação do Android foi estabilizada temporariamente em paisagem, com o estado anterior salvo, e o usuário iniciou o teste. Os logs de 09:11–09:13 registraram **24 resultados completos: três rodadas para cada uma das oito combinações de cena/carga**, incluindo **OIT 3/3**. A validade do relatório privado dessa rodada não foi capturada; a completude dos resultados não certifica estabilidade térmica ou de frequência. [Evidência derivada](public/rotation-workaround.json).

A rotação automática e todos os parâmetros de orientação anteriores foram restaurados e conferidos. O [helper](../../../../quasar/scripts/faux-rotation-guard.py) somente altera temporariamente parâmetros do WindowManager; não inicia nem opera o Faux. O modo `restore` exige que o processo nativo já tenha terminado e verifica o estado restaurado.

O contorno não corrige o aplicativo: para evitar a transição problemática em novos testes, deixe a tela estabilizar na horizontal antes de iniciar o benchmark. A instalação e os parâmetros internos do Faux permanecem intactos.
