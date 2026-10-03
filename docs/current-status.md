# Estado vigente do Quasar

Atualizado em 2026-10-03. Este arquivo é um resumo de continuidade, não uma
segunda cronologia. Detalhe dos marcos em [PORT_STATUS](../PORT_STATUS.md);
resultados datados permanecem snapshots de sua própria execução.

## Base e caminho real

Mesa `26.3.0-devel` / `e1f3f372c4a661cd0e71a0cdafc4d469d56ecf35`,
overlay consolidado **0001–0022**. Graphics é RADV/NIR/ACO; o backend próprio
NIR/XIR/Quasar possui um subconjunto compute opt-in e fail-closed.
Build e limitações: [guia](../quasar/BUILDING.md),
[matriz compute](../quasar/docs/compute-matrix.md),
[aceitação NIR](../quasar/docs/nir-acceptance.md),
[evidência gráfica](../quasar/docs/graphics-evidence.md).

Regressão registrada: 220/220 entre ICDs Quasar; 210/220 contra Samsung,
ABI 9/3/0, P6 35/2/0. Não converter esses números em aprovação de jogos ou CTS.
0020 respeita VOPD; 0021 respeita `no_delay_alu`; 0022 corrige formatos de
vertex prolog/dynamic/GPL por descriptor gfx level. Fixes nativos comprovados
não eliminaram, individualmente, o hang ou o artefato do Cuphead.

## Trabalho ativo: 0.2.3 Cuphead visual

**Causa PROVEN; corrigido no driver.** A camada BCn e o Wrapper do Winlator emulam
BC1–BC3 em todo driver que não é o Samsung, e essa emulação quebra o upload do DXVK 2.x.
O visual5 (0022 + 0023 hang + 0024) faz o 940 reportar o driverID Samsung sob o Wrapper:
BC1–BC3 nativos como no stock, Cuphead correto no Ludashi de fábrica. A regressão continua
220/220. Cerca de 6 min de Cuphead sem DEVICE_LOST com o 0023, sem o diag6. 0023 e 0024
seguem como propostos até serem numerados na série.
[Resultados](../data/devices/SM-S926B/2026-10-03-cuphead-bcn-layer-14/RESULTS.md).
O histórico da investigação segue abaixo.

O usuário reportou que igualar opções do Wrapper não resolveu. O controle
stock × Quasar com DXVK 2.3 reproduziu o glitch sem descriptor buffer. Controles
sem GPL, sem DCC e com ACO conservador também não resolveram. Isso refuta
hipóteses específicas de suficiência/necessidade; não absolve componentes inteiros.
O probe A8 básico passou na sessão relatada; não houve imagem A8 no inventário
reportado do jogo. As capturas recentes ainda não estão publicadas como raw.

**visual1 TESTED** na retomada de2026-10-03: glitch reproduzido, sete grupos
omitidos e42 dumps. Omissão `20ff…` congela o frame, portanto não refuta esse
passe. Nenhum shader/recurso culpado nem correção foram comprovados.
**visual2** compilado, replay22+5/114 PASS e ZIP enviado ao telefone para
captura de estado CPU/descriptors/binário. Nova abertura no jogo pendente.
[Resultados desta rodada](../data/devices/SM-S926B/2026-10-03-cuphead-visual-13/RESULTS.md).

[Sessão completa, hipóteses e pendências](investigations/cuphead-0.2.3/README.md).

## Hang: progresso preservado, separado do visual

Cuphead0022 puro perdeu o device. Diag6 contornou o ponto de travamento na
janela registrada: progresso sem novas falhas instrumentadas, GTO215/GPF0.
Não prova causa raiz ou estabilidade ilimitada: HANG altera batching,
serialização, waits e breadcrumbs.
[Evidência](../data/devices/SM-S926B/2026-10-02-gpu-report-12/RESULTS.md) e
[explicação](../archive/documentation/investigations/diag6-hang-recovery.md).

O merge `87530a30d` importou a proposta **0023**: partial flush após draws/
dispatches, controlado por `RADV_XCLIPSE_HANG_WA`. O colaborador registrou
GTA SA/SM-S721B correto por nove minutos no modo 1 e falha no controle desligado.
**Cuphead e SM-S926B NOT TESTED nessa proposta.** É workaround, não causa raiz
isolada. Diag7/8 permanecem fora do escopo ativo da 0.2.3 Cuphead.
[Proposta](../quasar/radv-integration/mesa-26.3-devel/fix-hang-940-20261003/README.md) ·
[evidência recebida](../data/devices/SM-S721B/2026-10-03-gtasa-hang/RESULTS.md).

## Continuidade e manutenção

Canônico: `C:/Users/usuario/Documents/Quasar`. O mirror
`C:/Users/usuario/Documents/ChatGPT/quasar` é junction para o canônico;
ambos compartilham código/docs/Git. Não criar sincronização por cópia.

[Mapa do repositório](repository-layout.md), [índice](README.md),
[auditoria/reorganização](maintenance/2026-10-03-repository-audit.md) e
[histórico anterior](../archive/documentation/status/current-status-through-2026-10-02.md).
A rodada de manutenção anterior foi documental/estrutural. A retomada Cuphead
posterior usa ADB/visual1 e prepara visual2; não muda configs do launcher,
não integra automaticamente0023 nem anuncia correção visual.
