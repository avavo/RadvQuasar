# Pacotes Quasar adrenotools

Versão atual: [v0.4.1 — BCn exato próprio](quasar4-own-bcn-20261015/README.md), com Mesa no repositório. [Validação e limites](../../data/devices/SM-S926B/2026-10-15-own-bcn/README.md). As entradas abaixo preservam versões anteriores.

Versão local atual: [v0.3.1 — revisão dos resíduos](quasar4-owned-residual-20261014/README.md). A [auditoria corrigida](../../reports/audits/jimvulkan-residual-review-20261014/README.md) registra 206 linhas coincidentes, incluindo código executável de compatibilidade; não afirma “zero Jim”. Novas políticas e testes MSAA foram acrescentados. Seleção do driver no launcher não alterada.

As entradas abaixo preservam o histórico anterior.

Histórico: [Quasar v0.3.0 — substituições auditadas](quasar4-owned-20261014/README.md), com revisão dos 66 arquivos e testes nativos no SM-S926B. Pacote no PC; seleção no launcher não alterada. [Auditoria e trechos preservados](../../reports/audits/jimvulkan-replacement-20261014/README.md).

Entrega anterior no telefone: [Quasar v0.2.7 Paridade](quasar4-parity-20261014/README.md), 14/10/2026. ZIP no Download com hash conferido; seleção não alterada. [Perfil e limites](../../quasar/radv-integration/magellan-quasar4-parity/README.md).


**Histórico: [perf-restored](perf-restored/README.md)**: 0001–0029 + 0033–0039,
desempenho recolocado; BCn/ASTC 0030–0032 e addons fora. ID/nome preservados,
replay/build PASS; título/tutorial do Cuphead limpos capturados e gameplay
correto relatado. Validação ampla e culpado individual continuam OPEN.
Rollback29 FAIL visual relatado pelo usuário; outras composições são histórico.

**Candidato histórico: [extensions250-r1](extensions250-r1/README.md)**, extensions250 +
0045: corrige o erro de SRV BC7 do RE2 DX11 sob o Wrapper. BC1–BC3 inalterados;
texturas BC4–BC7 no jogo ainda dependem da camada BCn do launcher.

**Candidato anterior: [extensions250](extensions250/README.md)**, perf-restored +
0040–0044: 250 device extensions medidas no ICD (227 pelo Wrapper); sondas
GPU e regressão de cenas PASS, jogos pendentes. Knob `batch250` volta à
lista do extensions3. ZIP no PC.

**Candidato anterior: [extensions3](extensions3/README.md)**, perf-restored +
0040–0042. Três extensões novas, ICD226/Vulkan1.4.363; testes CPU/API e
barycentric GPU no escopo dos resultados. Não ativo: Wrapper final,
comparação dos readbacks e Cuphead pendentes. ZIP pronto no PC.

Histórico abaixo atualizado originalmente em 2026-10-06. Cada pasta versiona metadados/instruções; ZIP/SO
de build não devem entrar automaticamente no Git. Importar um ZIP e selecionar
o driver são ações distintas da sua existência em Downloads.

| Variante | Papel / estado | Referência |
| --- | --- | --- |
| **Paridade / v0.2.7 — 14/10** | 23 patches, 13 extensões adicionais, proteção Samsung, integrada e quatro filas; BC4–BC7 por computação. 33 registros PASS, oito pares nativos exatos, dois SKIP; jogos/CTS pendentes | [Entrega](quasar4-parity-20261014/README.md) |
| Integrada / v0.2.6 — 14/10 | Delta de classificação sobre Compat 9; antecessor da Paridade | [Entrega](quasar4-integrated-20261014/README.md) |
| Quasar 4 / Throughput / Compat — 12–14/10 | Perfis e candidatos que compõem a sucessão da Paridade; resultados por build | [Histórico](../../docs/history/quasar4-parity-20261014.md) |
| cuphead-upload1 DIAGNOSTIC | r2 + captura limitada de quatro uploads BC3 1024×512. Sonda de captura PASS; não fix visual | [Guia](cuphead-upload1/README.md) / [evidência](../../data/devices/SM-S926B/2026-10-06-cuphead-upload-36/RESULTS.md) |
| **perf6-r2 EXPERIMENTAL** | r1 + 0039: identificação Xclipse 940 para camada BCn antiga por nome. A/B BC3/core corrigido; 24 pares exatos Samsung. **Cuphead/r2 TESTED / FAIL visual** | [Guia](perf6-r2/README.md) / [evidência](../../data/devices/SM-S926B/2026-10-06-cuphead-name-35/RESULTS.md) |
| **perf6-r1 EXPERIMENTAL** | Perf6 + 0038: lifecycle/concorrência/escopo ADPF. Replay 38/114, build e lifecycle C com mock no S926B PASS; serviço real/GPU/jogos/FPS não revalidados | [Guia](perf6-r1/README.md) / [auditoria](../../data/devices/SM-S926B/2026-10-06-perf6-audit-34/RESULTS.md) |
| perf2–perf6 EXPERIMENTAL | Série 0033–0037. Perf6 original FAIL visual no Cuphead/vanilla; r1 corrige ADPF e r2 acrescenta identificação por nome. Artifacts anteriores preservados | [perf2](perf2/README.md), [perf3](perf3/README.md), [perf4](perf4/README.md), [perf5](perf5/README.md), [perf6](perf6/README.md) |
| **geom8 / v0.2.5** | **Geom7 + 0030/0031:** sondas BCn 540/540; geometria 10/10. Usuário testou RDR2: visual/FPS igual a lt2; não PASS geral de jogo. Esperas seguras mantidas | [Guia](geom8/README.md) / [BCn](../../data/devices/SM-S926B/2026-10-05-bcn-0030-28/RESULTS.md) |
| **perf1 EXPERIMENTAL** | Geom8, espera modo 2. RDR2 TESTED / FAIL, ERR_GFX_STATE relatado; não promover | [A/B](perf1/README.md) / [logs](../../data/devices/SM-S926B/2026-10-05-rdr2-benchmark-geom8-perf1-30/RESULTS.md) |
| **astc1 EXPERIMENTAL** | Geom8 + 0032, ASTC opt-in. Sampling UNORM 940 4/4, transcode executado com perda prevista; qualidade não aprovada. RDR2 observado não ativou ASTC | [Guia](astc1/README.md) / [GPU](../../data/devices/SM-S926B/2026-10-05-astc-device-32/RESULTS.md) |
| geom7 / 0029 | Sem CP DMA shader prefetch; RDR2 18 min sem erro GPU no diagnóstico equivalente, visual/FPS abertos | [Guia](geom7/README.md) / [resultado](../../data/devices/SM-S926B/2026-10-05-rdr2-dispatch-26/RESULTS.md) |
| rdr2-lt2 / histórico de FPS maior | Base geom7 + recorder/marcadores e guard WAIT_AVAILABLE; não é só logging, nem benchmark pareado | [Guia](rdr2-lt2/README.md) / [comparação](../../docs/investigations/rdr2-vulkan/geom7-vs-lt2.md) |
| geom6 / 0028 | Espera antes de liberar preâmbulos substituídos; hang do jogo persistiu | [Guia](geom6/README.md) / [resultado](../../data/devices/SM-S926B/2026-10-05-rdr2-preamble-0028-25/RESULTS.md) |
| geom5 / 0027 | Handshake PWS de flush; hang do jogo persistiu | [Guia](geom5/README.md) / [resultado](../../data/devices/SM-S926B/2026-10-05-rdr2-pws-0027-24/RESULTS.md) |
| geom4 / 0026 | Base scratch GFX11 corrigida; hang do jogo persistiu | [Guia](geom4/README.md) / [resultado](../../data/devices/SM-S926B/2026-10-05-scratch-0026-23/RESULTS.md) |
| 0022 / v0.2.2 | Série consolidada; Cuphead puro falhou | [Evidência](../../data/devices/SM-S926B/2026-10-02-vertex-prolog-11/RESULTS.md) |
| diag6-hang | Diagnóstico; progresso de gameplay registrado, não fix isolado | [Metadados](diag6-hang/meta.json) / [resultados](../../data/devices/SM-S926B/2026-10-02-gpu-report-12/RESULTS.md) |
| **geom3 / v0.2.5 experimental** | **Pacote novo, opt-in:** ICD geom2 idêntico + companion BCn 0002; seleção do ZIP não ativa a camada. Estado compute 1260/1260; matriz final INCOMPLETE pela queda do ADB, jogos NOT TESTED. Downloads PC pronto, telefone pendente | [Ativação/limites](geom3/README.md) / [evidência](../../data/devices/SM-S926B/2026-10-04-geom3-bcn-19/RESULTS.md) |
| geom2 / v0.2.5 histórico | visual5 + 0025 revisado: 9/9 DXVK, 10/10 geometria, 220/220 Quasar 0019; RDR2 local FAIL naquela build. Vulkan 1.4 medido; 227 extensões OPEN (223/209) | [Guia](geom2/README.md) / [fechamento](../../data/devices/SM-S926B/2026-10-04-geometry-0025-closure-16/RESULTS.md) |
| rdr2-diag1 | Recorder sobre geom2; ERR_GFX_STATE com hang/reset capturado, não fix | [Guia](rdr2-diag1/README.md) / [captura](../../data/devices/SM-S926B/2026-10-05-rdr2-diag1-20/RESULTS.md) |
| rdr2-diag2 | A/B do guard: controles nativos PASS, mas jogo continua com timeouts/1–0 FPS; não fix do hang | [Guia](rdr2-diag2/README.md) / [resultado](../../data/devices/SM-S926B/2026-10-05-rdr2-sync-ab-21/RESULTS.md) |
| rdr2-diag3 | Primeiro GTO e 65 blobs capturados; hang permanece. Controle 920 old aborta por opção SC desconhecida antes do gameplay; comparação INCOMPLETE | [Guia](rdr2-diag3/README.md) / [captura e entrega](../../data/devices/SM-S926B/2026-10-05-rdr2-diag3-capture-22/RESULTS.md) |
| geom1 / v0.2.5 | Histórico anterior ao fix LDS: 8/10 geometria | [Guia](geom1/README.md) / [resultados](../../data/devices/SM-S926B/2026-10-04-geometry-0025-15/RESULTS.md) |
| **visual5 / v0.2.3** | **Validado no Cuphead.** 0022 + 0023 (hang) + 0024 (driverID Samsung sob o Wrapper): correto e sem DEVICE_LOST na janela registrada; regressão 220/220 | [Guia](visual5/README.md) / [resultados](../../data/devices/SM-S926B/2026-10-03-cuphead-bcn-layer-14/RESULTS.md) |
| visual1–visual4 | Diagnósticos da bisseção do Cuphead (omissão/dump, estado/descriptors, constantes, textura); substituídos pelo visual5 | [visual1](visual1/README.md), [visual2](visual2/README.md), [visual3](visual3/README.md), [visual4](visual4/README.md) |
| 0023 proposto | Workaround de hang; entra no visual5 | [Patch e validação](../../quasar/radv-integration/mesa-26.3-devel/fix-hang-940-20261003/README.md) |
| 0024 proposto | driverID Samsung sob o Wrapper; entra no visual5 | [Patch e validação](../../quasar/radv-integration/mesa-26.3-devel/wrapper-driver-id-20261003/README.md) |
| 0017–0019 e diag1–diag5 | Histórico; não selecionar como “último” por este índice | [Histórico de pacotes](../../archive/documentation/packages/adrenotools-through-2026-10-01.md) |

Layout adrenotools: `meta.json` + `vulkan.quasar.so` na raiz do ZIP.
Geom8 e perf1 entregues no Download do telefone e Downloads do PC; identidade
dos artifacts verificada no [manifest](../../data/devices/SM-S926B/2026-10-05-performance-0031-29/package-manifest.json).
API mínima e identidade são definidas pelos metadados da variante. Conferir
evidência do cenário, não interpretar versão do nome como compatibilidade.

[Investigação 0.2.3](../../docs/investigations/cuphead-0.2.3/README.md) ·
[build](../../quasar/BUILDING.md).
