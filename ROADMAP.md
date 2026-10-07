# Roadmap Quasar

Atualizado em 2026-10-06. Estado vigente em
[docs/current-status.md](docs/current-status.md). Escopo de cada milestone
não se amplia por resultados recebidos de outros jogos.

**Direção vigente:** [perf-restored](packages/quasar940-adrenotools/perf-restored/README.md),
0001–0029 + 0033–0039. Desempenho recolocado a pedido explícito do usuário;
BCn/ASTC 0030–0032 e addons retirados. ID/nome preservados; replay/build PASS,
título/tutorial limpos capturados e gameplay correto relatado pelo usuário.
Rollback29 falhou. Preservar esta base; culpado individual e validação ampla
seguem OPEN, não retomar BCn/ASTC sem reprodução e regressão do Cuphead.

**Pedido seguinte:** maximizar extensões úteis. Três em extensions3; depois
pedido de 250: **extensions250** (0043/0044) mede 250 no ICD e 227 pelo
Wrapper; sondas GPU PASS, jogos pendentes. [Triagem e interoperabilidade](quasar/docs/vulkan-extension-expansion.md).

| Marco | Estado | Limite / próximo critério |
| --- | --- | --- |
| **extensions250 / 0043–0044** | **ICD 250 / Wrapper 227 medidos; sondas GPU direto/Wrapper e 220/220 readbacks PASS** | Cuphead, RDR2, DX12 (VALVE_*); Bloodborne/Bachata OPEN; isolar falhas com o knob `batch250`/por nome. [Resultados](data/devices/SM-S926B/2026-10-06-vulkan-extensions-250/RESULTS.md) |
| **extensions3 / 0040–0042** | **Três acréscimos, ICD226/API1.4.363; API/debug e barycentric GPU passam no escopo registrado** | Recuperar/readback byte-comparison, Wrapper e APIs finais, Cuphead; não promover +20 nem jogos/CTS como provados. [Provas](data/devices/SM-S926B/2026-10-06-vulkan-extensions-37/RESULTS.md) |
| **perf6-r2 / 0039 Cuphead** | **Causa por nome PROVEN no reproducer; patch/build/24 pares Samsung PASS; jogo FAIL visual** | Restante OPEN com BC3 nativo confirmado. Isolar bytes reais de upload, não promover PASS nativo a correção do jogo. [Evidência](data/devices/SM-S926B/2026-10-06-cuphead-name-35/RESULTS.md) |
| **perf6-r1 / 0038** | **Lifecycle/concorrência ADPF corrigidos; replay/build/testes PASS** | Mock ADPF no S926B, sem GPU. Serviço real/jogos/FPS e regressão gráfica NOT TESTED. [Auditoria](data/devices/SM-S926B/2026-10-06-perf6-audit-34/RESULTS.md) |
| **perf2–perf6 / 0033–0037** | **Implementados/compilados, experimentais** | Não promovidos por ganho de FPS; perf6 original tem defeitos estáticos corrigidos no r1 |
| **geom8 / 0030+0031** | **Sondas BCn PASS, visual/FPS do RDR2 sem melhora relatada frente a lt2** | 540/540 casos nativos; não equivalem a validação de jogo. [Resultados](data/devices/SM-S926B/2026-10-05-bcn-0030-28/RESULTS.md) |
| **perf1 / FPS** | **TESTED / FAIL no RDR2; ERR_GFX_STATE relatado** | Causa OPEN; modo 2 não promovido. Default geom8 continua modo 1. [Logs](data/devices/SM-S926B/2026-10-05-rdr2-benchmark-geom8-perf1-30/RESULTS.md) |
| **0032 / ASTC** | **UNORM nativo 4/4; transcode BC4/5/7 executado, opt-in** | Qualidade não aprovada, sRGB/mips/arrays/estado compute abertos. RDR2 astc1 não ativou ASTC; sem ganho de FPS comprovado. [GPU](data/devices/SM-S926B/2026-10-05-astc-device-32/RESULTS.md) |
| P5 / P5.2 compute | Fechado no subconjunto | Limites e fail-closed na matriz compute |
| P6 primeiro triângulo | Comprovado no 940 | História de contexto/register layout preservada |
| P7 base gráfica e aplicações | Funcional no subconjunto | Jogos/CTS não recebem PASS global |
| 0001–0022 | Série consolidada | Fixes/reprodução/evidência nativa versionados |
| 0023 hang | Proposto; GTA SA/S721B e Cuphead/S926B validados | Numerar na série; medir o custo de FPS |
| **0.2.3 Cuphead visual** | **Resolvido no driver (0024, visual5)** | Numerar 0024 na série |
| 0.2.4 problemas compartilhados | Coberto pela 0.2.3 (relato do usuário: os jogos previstos funcionaram com o ID Samsung) | BC4–BC7 e alias KHR seguem como defeitos da camada BCn dos launchers |
| **0.2.5 compatibilidade ampliada** | **Geometria: geom2 / 0025 revisado** | Sondas DXVK 9/9, geometria 10/10, 220/220 Quasar 0019. Dois casos corrigidos com alinhamento LDS; RDR2 local FAIL, demais jogos não revalidados. Vulkan 1.4 medido, 227 extensões OPEN (223/209). [Resultados](data/devices/SM-S926B/2026-10-04-geometry-0025-closure-16/RESULTS.md) |
| geom4 / 0026 scratch | Proposto; RDR2 ainda trava (mesmo ponto, 1 timeout → DEVICE_LOST) | Shaders com scratch davam page fault + hang no geom2; com 0026 idênticos ao stock (até 524.288 threads). Geometria 10/10, P7.2 9/9, 220/220. [Resultados](data/devices/SM-S926B/2026-10-05-scratch-0026-23/RESULTS.md) |
| **geom5 / 0027 barreiras PWS** | **Proposto; RDR2 ainda trava (313 s, 1 timeout); diagnóstico rdr2-pws1 enviado** | Hang do RDR2 com a mesma assinatura do GTA (ME esperando fence de flush CB/DB); o stock usa PWS e nunca `WAIT_REG_MEM`. 0027 copia o stock. Sonda de barreira sem erro, geometria 10/10, P7.2 9/9, 220/220. [Resultados](data/devices/SM-S926B/2026-10-05-rdr2-pws-0027-24/RESULTS.md) |
| **geom6 / 0028 lifetime dos preâmbulos** | **Proposto; RDR2 ainda trava (268 s, sem page fault); diagnóstico rdr2-lt1 enviado** | Diagnóstico rdr2-pws1: na entrada do gameplay o RADV libera os preâmbulos antigos com CS pendentes; page fault exatamente no preâmbulo liberado, depois hangs. 0028 espera a fila antes de liberar. Geometria 10/10, scratch exato, P7.2 9/9, 220/220. [Resultados](data/devices/SM-S926B/2026-10-05-rdr2-preamble-0028-25/RESULTS.md) |
| **geom7 / 0029 sem prefetch CP DMA** | **RDR2 funciona no diagnóstico equivalente (18 min, 0 erro de GPU); geom7 de produção enviado** | O primeiro hang era o ME parado após um dispatch seguido do prefetch de shader via CP DMA, que o stock nunca usa. Geometria 10/10, scratch exato, P7.2 9/9, 220/220. Abertos: vegetação com triângulos errados, FPS/áudio. [Resultados](data/devices/SM-S926B/2026-10-05-rdr2-dispatch-26/RESULTS.md) |
| geom3 / BCn extra | Experimental opt-in, sem promoção | ICD geom2 + companion 0002; estado compute 1260/1260, CPU staging 7/7; matriz final interrompida pelo ADB. [Ativação/limites](packages/quasar940-adrenotools/geom3/README.md) |
| CTS e estabilidade geral | Em aberto | Validação por recursos/cenários, não inferida de screenshots |

## 0.2.5 — próximos critérios

**Prioridade vigente:** preservar perf-restored (Cuphead correto confirmado)
e validar o lote de extensões antes de promoção; ampliar implementações reais
conforme [gates e contratos](quasar/docs/vulkan-extension-expansion.md).
Não reintroduzir 0030–0032 nem editar o launcher para subir a contagem.

**Plano histórico anterior ao perf-restored:** corrigir a corrupção restante do Cuphead; perf6-r2
foi testado e ainda falha. BC3 nativo aparece no log, as dimensões reais
BC3/A8 passam nos controles simples. Capturar o upload do jogo com o
[diagnóstico limitado](data/devices/SM-S926B/2026-10-06-cuphead-upload-36/RESULTS.md)
e comparar os mesmos bytes em Samsung/Quasar. O 0039 complementa o ID do
0024 e corrige a sonda; não resolve sozinho o jogo. Sem reverter fixes GPU
ou mudar ASTC sem evidência causal.
Depois, validar ADPF/cache e FPS com defaults conservadores,
primeiro confirmando aceitação do serviço ADPF e reaproveitamento do cache entre
aberturas. Só depois A/B de um knob por vez e regressão GPU pertinente. Não
declarar FPS/estabilidade pelo build ou pelo mock. O controle ASTC UNORM já passou;
sRGB/combinações e qualidade real ainda faltam, sem promover o encoder lossy.
BC6H/SNORM corretos ficam em fallback. A/B geom8/perf1 já foi feito: geom8≈lt2,
perf1 FAIL; causa e FPS contemporâneo permanecem abertos. O plano anterior era:
testar geom8 no mesmo trecho do RDR2 (BCn correto,
modo seguro), depois perf1 como A/B de uma variável. Medir frametimes/FPS e
contadores GPU; não promover modo 2 só por microbenchmark. Investigar pressão
de memória/CPU se o ganho for insuficiente; não retornar a planos BC com perda.
Os passos geom2–6 abaixo são histórico da investigação, já continuada até
0029/geom7. Grow-test segue suspenso. Contrato de extensões e CTS continuam
abertos, sem anuncio fictício de suporte.

**Lt2 > geom7 em FPS (relato):** priorizar a diferença de guard de materialização
no próximo isolamento, sem misturar com o A/B geom8/perf1 já anunciado.
[Evidência e limites](docs/investigations/rdr2-vulkan/geom7-vs-lt2.md).

1. Validar geom2 em jogos, incluindo rechecagem de Cuphead/GTA e DXVK 1.10.x;
   registrar cenário e desempenho, sem transferir o PASS do visual5.
2. Dois limites de geometria fechados com sondas e controle stock. Resolver
   o contrato de 227 extensões com lista nominal e compatibilidade do Wrapper,
   sem anunciar suporte fictício ou inferir CTS da API reportada.
3. Manter a regressão 220/220 Quasar; ampliar a matriz conforme novos caminhos
   forem exercitados. Não inferir DX12/Vulkan geral, mesh/task ou CTS destes testes.
4. RDR2/Vulkan: FAIL externo e local; diag1 capturou hang/reset/DEVICE_LOST,
   CS 9037. [Evidência](data/devices/SM-S926B/2026-10-05-rdr2-diag1-20/RESULTS.md).
   Diag2 corrigiu o guard nos controles, mas os timeouts/1–0 FPS persistiram
   no jogo. Analisar lifetime/scratch e o primeiro hang; tentativa nativa
   de crescimento suspensa após reboot sem resultado. Preferir inspeção sem
   dispatch antes de novos workloads; não promover o guard como fix do jogo.
   Scratch: no geom2 todo shader com scratch dá page fault + hang; o 0026
   corrige nas sondas, mas o RDR2 com o geom4 trava no mesmo ponto. O STALL
   do diag3 tem a assinatura do hang do GTA (fence de flush CB/DB que nunca
   chega); o 0027 troca essa espera pelo PWS do stock. Próximo: o mesmo
   trecho do RDR2 com o geom5.
5. BC1–BC3: [120 pares nativos exatos](data/devices/SM-S926B/2026-10-04-bcn-native-closure-18/RESULTS.md)
   com camada original; controle concluído, sem patch novo. Filtering/arrays/
   streaming e demais caminhos não recebem PASS destes testes.
   O hardening BCn amplo é candidato separado, não altera a produção.
6. Geom3: reconectar o ADB, recuperar capturas e executar matriz final nova
   com Samsung pareado antes de testar jogos. Transfer-src/readback comprimido
   continua fail-closed; não remover restrições para fingir compatibilidade.
   Seleção do ZIP não ativa a camada automaticamente; manter a original intacta.

`RADV_XCLIPSE_GE_WAVE64=1` é A/B, não recomendação de uso: pode restaurar o hang
de GS comum. A milestone não está concluída.

## 0.2.3 — sequência de saída (concluída em 2026-10-03)

Todos os passos abaixo foram cumpridos:
[causa, evidência, correção e testes](data/devices/SM-S926B/2026-10-03-cuphead-bcn-layer-14/RESULTS.md).

1. Instrumentar apenas o que ajude a localizar a corrupção do Cuphead.
2. Isolar draw/shader/recurso/estado com menor A/B, sem presumir a causa.
3. Confirmar com evidência adicional e um reproducer quando possível.
4. Implementar a menor correção correta; draw skip não é uma solução.
5. Validar menu, loading, gameplay, transições, efeitos, HUD, personagens,
   background e partículas, com regressões pertinentes ao caminho alterado.
6. Registrar causa, evidência, arquivos, testes e limites. Se não houver causa
   determinada, manter OPEN; não inventar solução.

[Investigação recente](docs/investigations/cuphead-0.2.3/README.md) ·
[matriz compute](quasar/docs/compute-matrix.md) ·
[roadmap histórico](archive/documentation/roadmaps/roadmap-through-2026-10-01.md).
