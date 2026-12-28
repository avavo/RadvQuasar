# Investigations

## Current review

- [Ludashi 5.0 Hotfix graphics review](ludashi-5-hotfix-graphics.md)
- [Quasar 0.5.0 Xclipse R3 and R12 review](quasar-050-xclipse-r3.md)
- [Quasar 0.5.0 integration and device log review](quasar-050-integration.md)

## Historical findings (13 December 2026)

- [RDR1 launch in BannerHub](rdr1-bannerhub-20261213.md): WSI platform,
  SDMA and user-fence fixes; debug build Q reached the first-run privacy screen.
  The release S build is compiled but has not been installed on-device.
- [RDR2 reset, BO lifetime, and BC7 color regression](rdr2-reinicio-jim-20261212.md):
  v0.4.9h/i reset evidence, the unconfirmed v0.4.9k lifetime fix, and the
  v0.4.9M BC7 default correction. There is no RDR2 game result for v0.4.9M/N/S.
- [FauxVkTest and profile comparison](faux-comparacao-20261212.md):
  per-profile results for v0.4.9a, k and l and the limits of the isolated checks.
- [DXVK/VKD3D capability probes](../../data/devices/SM-S926B/2026-12-13-dxvk-vkd3d-compatibility/README.md):
  v0.4.9M passes the recorded requirements gates on Quasar RADV; the probe
  does not run a translation layer or a game.
- [v0.4.9N ADPF change](../../quasar/radv-integration/vendored-mesa-v049n/ADPF-ASYNC.md):
  reporting moved to a worker; the device latency impact has not been measured.

## Historical checkpoints

- [Mesa refresh, BC6H/BC7 defaults and validation, 2 November](repository-refresh-20261102.md).
- [RDR2 memory error and legacy drain override, 2 November](rdr2-memory-regression-20261102.md).
- [Mesa 27 source refresh and RE9 variants, 30 October](mesa-refresh-20261030.md).

The entries below are historical unless a newer linked report says otherwise.
Each result applies only to the package, source profile and test scope stated
in that record.

October memory candidate: [BC7 option conflict](bc7-memory-preference-20261020.md).
Seventeen paired image comparisons and bounded uploads pass. Game exits
remain unresolved. [Extension review](extension-contract-review-20261020.md)
records a rejected interlock attempt and missing pageable-memory contract.
The [BC6H HDR r2 prototype](bc6h-astc-hdr-r2-20261020.md) improves quality,
but native sampling is still blocked and no carrier is enabled.

Standalone October encoder prototype: [BC6H→ASTC HDR](bc6h-astc-hdr-prototype-20261019.md).
34,304 independent host blocks and 3,585 GPU compute cases pass. Native HDR
sampling is not exposed for the queried formats, and lossy quality is still
open; there is no new runtime selector or driver ZIP.

October encoder optimization: [ASTC optimization](astc-optimization-20261019.md).
Palette/selector reuse for BC5 and invariant reuse for BC7; exact prior output
on 1,376,512 host blocks. Arm decoder and SPIR-V validation pass. No ADB was
used; GPU performance remains unmeasured. BC7 8×8 stays optional and lossy.

October source review: [port contract r9](port-contract-r9-20261019.md).
Preamble routing, eleven geometry decisions, DCC/MSAA and unused macros;
4,981,600 host pairs plus 33,600 r8 controls agree. Device validation is pending.
Ten windows and 42 short lines remain reviewed, with no zero-ancestry claim.

Previous source review: [port residuals r8](port-policy-residuals-r8-20261019.md).
Two inherited integrations rewritten; 33,600 host comparisons agree. The broader
cross-file audit retains 12 reviewed matches and does not certify zero ancestry.
Device validation of the new library is pending.

October source addition: [optional BC7 ASTC 8×8](bc7-astc8-option-20261019.md),
default off, with separate cache identity, partial-update handling and measured
image requirements. The encoder is lossy and the delivered package is separate.

Working source: [seventh port-policy round, 19 October](port-policy-schema-r7-20261019.md),
nine remaining context matches to zero through explicit contracts, grouped
dispatch and canonical exports. Zero is not an authorship certificate.
[Expanded r7 validation](../reports/audits/quasar-port-policy-r7-expanded-20261019/README.md)
adds 88 paired BCn cases, descriptor/reset and synchronization controls and
actual pipeline-cache interchange, preserving CPU failures and default-policy SKIPs.
[Runtime r6](port-policy-runtime-r6-20261019.md), [identity r5](port-policy-identity-r5-20261019.md),
[platform r4](port-policy-platform-r4-20261019.md), [routing r3](port-policy-routing-r3-20261019.md),
[integration r2](port-policy-integration-r2-20261019.md) and the
[first review](port-policy-reimplementation-20261019.md) retain their validation
and limits. The original 190 fragments remain documented.

October working-source reports: [Quasar 0.4.6 MM Memory r2 review](mm-memory-r2-review-20261019.md),
[Miles Morales memory investigation](spiderman-mm-memory-20261018.md), and the
[0.4.5 / BCN R4 / RE4 checkpoint](quasar-045-re4-checkpoint-20261018.md).
The active BCn settings are in the [current guide](../bcn-configuration.md).
The [BC4–BC7 R4 round is completed](bcn-r4-20261017.md), with its selected
representations, 118-process validation and precision/performance limits.
[RE4 startup](re4-startup-performance-20261018.md),
[reduced configuration](re4-auto-profile-20261018.txt),
[Wine self-context experiment](wine-ntcontinue-server-calls-20261018.md) and
[XVKD3D/GoW analysis](xvkd3d-gowr-memory-20261017.md) record separate scopes.
See [current status](../status/STATUS.md) for the active package.
Older investigations below retain the assumptions and negative results of their dates.

Investigations retain hypotheses, A/B conditions, results and limits beside
the evidence links. Code and patches remain in the source modules; device logs
and results are indexed by device and session.

## Concluída

- **Paridade Vulkan, 14/10:** [Quasar 4 Paridade](../../quasar/radv-integration/magellan-quasar4-parity/README.md),
  com as 13 extensões ausentes, quatro filas e memória protegida pelo heap Samsung.
  BC1–BC7 exportados; BC4–BC7 por computação. A prova externa BC4 com endpoints
  iguais foi invalidada pelo usuário; decodificação nativa no silício segue inconclusiva.

- **BC1–BC3, revisão de 14/10:** [232 pares idênticos ao Samsung](bc123-review-20261014.md),
  incluindo filtros, mipmaps, arrays/3D, views sRGB, gather/alpha e uploads
  legacy/core/KHR. Corrigidos o tratamento da referência min/max e o gating
  da sonda; decoder nativo preservado. Jogos/CTS e min/max GPU não validados.

- [0.2.3 — corrupção visual do Cuphead](cuphead-0.2.3/README.md): **resolvida no
  driver**. A causa era a emulação BCn da camada e do Wrapper dos launchers, escolhida
  pelo driverID; a correção é o 0024 com o pacote visual5.
  [Resultados](../../data/devices/SM-S926B/2026-10-03-cuphead-bcn-layer-14/RESULTS.md).

- **BC1–BC3, subconjunto nativo revisado:** [120 pares exatos contra Samsung](../../data/devices/SM-S926B/2026-10-04-bcn-native-closure-18/RESULTS.md)
  com camada original do Ludashi; controle concluído sem novo patch nativo.
  Não é CTS, prova do RDR2 ou validação de todos os caminhos BCn.
  [Hardening extra da camada](../../packages/bcn-layer/EXPERIMENTAL.md) não promovido.

## Ativa

- **RE2 / r7, ASTC e materiais (10/10):** [implementação, decompilação e controles](re2-r7-bcn-astc-20261010.md).
  BC5/BC7 ASTC por padrão, encoder e views sRGB corrigidos nas sondas;
  DX12 abriu, mas usuário confirmou materiais ainda defeituosos, inclusive
  sem anisotropia. Assertion do amigo ainda sem stack causal.

- **RE2 DX12 / abertura (09/10):** [resultado e evidência](../../data/devices/SM-S926B/2026-10-09-re2-dx12-39/RESULTS.md).
  O 0046/r2 corrige o erro de heap com a camada original. O congelamento
  persistiu com o driver sozinho; present_wait desligado + TSO ligado
  permitiram chegar ao menu, com funcionamento confirmado pelo usuário.
  Configuração salva; aberturas repetidas e texturas ainda não validadas.

- **RE2 / BC4–BC7 e RAM (09/10):** [pesquisa de contornos](re2-textures-memory-20261009.md).
  0003 pronta para teste no jogo; R8/RG8 propostos para reduzir expansão;
  BC7 ASTC depende de qualidade, sRGB e pico de RAM. Sem mudança de pacote/launcher.

- **Cuphead/perf6 / seleção BCn por nome:** [0039 e evidência](../../data/devices/SM-S926B/2026-10-06-cuphead-name-35/RESULTS.md).
  Camada diferente da do Ludashi; ID Samsung não basta. Reproducer corrigido
  pelo nome Xclipse 940, 24 pares exatos stock; **jogo/r2 ainda FAIL visual**.
  [Uploads reais e filas](../../data/devices/SM-S926B/2026-10-06-cuphead-upload-36/RESULTS.md)
  em investigação; não confundir a correção da sonda com a do jogo.

- **Perf6 / perf6-r1 (2026-10-06):** [auditoria e correção ADPF](../../data/devices/SM-S926B/2026-10-06-perf6-audit-34/RESULTS.md).
  Lifecycle/concorrência corrigidos; teste C no S926B com mock PASS. GPU/jogo/FPS não revalidados.

- **BCn → ASTC experimental:** [0032](../../quasar/radv-integration/mesa-26.3-devel/bcn-astc-20261005/README.md),
  [pesquisa Lee/GameNative/Winlator Mali](../references/bcn-astc-transcode.md).
  [Sampling UNORM 940 4/4 e transcode executado](../../data/devices/SM-S926B/2026-10-05-astc-device-32/RESULTS.md);
  qualidade adversarial não aprovada, combinações/FPS em aberto.

- **BCn geom8 / FPS:** [0030/0031](../../quasar/radv-integration/mesa-26.3-devel/bcn-decode-20261005/README.md),
  [540 casos BCn](../../data/devices/SM-S926B/2026-10-05-bcn-0030-28/RESULTS.md),
  [medições de desempenho e perf1](../../data/devices/SM-S926B/2026-10-05-performance-0031-29/RESULTS.md).
  Formatos internos corrigidos nas sondas; usuário relata geom8≈lt2 e perf1 FAIL.
  Causa do erro e perfil de FPS contemporâneo OPEN.

- **0.2.5 — geometria/compatibilidade:** [0025](../../quasar/radv-integration/mesa-26.3-devel/geometry-ngg-only-20261004/README.md),
  [sondas e limites](../../data/devices/SM-S926B/2026-10-04-geometry-0025-closure-16/RESULTS.md).
  Geom2: 9/9 DXVK, 10/10 geometria, 220/220 Quasar; jogos locais não testados nesta rodada.
- **RDR2 desempenho / perf2–perf6 (2026-10-06):** [mapa de desempenho e otimizações](rdr2-vulkan/performance-map-20261006.md):
  0033 ADPF (driver informa orçamento de quadro e threads críticas ao Android), FEX 2609 + DiskCache,
  `vk-alu-bench` para regras de ISA. Compilado; não testado no aparelho.
- **RDR2 geom8 × perf1 (logs):** [SIGSEGV de áudio registrado; erro do perf1 sem primeiro VkResult causal, janela GPU incompleta](../../data/devices/SM-S926B/2026-10-05-rdr2-benchmark-geom8-perf1-30/RESULTS.md).
- [RDR2 / Vulkan — capturas e correções](rdr2-vulkan/README.md): falhas locais
  em geom2–6; 0026–0029 isolados, diagnóstico equivalente ao geom7 rodou 18 min
  sem erro GPU. Visual/FPS continuam em investigação, CTS não inferido.
- 0.2.4: o [roadmap](../../ROADMAP.md) registra relato positivo dos jogos
  previstos com o ID Samsung. BC4–BC7 e o alias KHR da camada BCn antiga
  eram limites técnicos do 0025; a emulação interna BC4–BC7 foi corrigida no
  0030. A camada externa não recebe PASS por transferência.

## Contexto anterior / referências

- [Diag6 e avanço de estabilidade](../../archive/documentation/investigations/diag6-hang-recovery.md).
- [Memória/sync e evidências negativas](../../archive/documentation/investigations/memory-sync-investigation.md).
- [Comparação JimVulkan](../references/jimvulkan-xclipse-comparison.md).
- [Portabilidade 530/920](../references/xclipse-530-920-portability-map.md).
- [Workaround 0023](../../quasar/radv-integration/mesa-26.3-devel/fix-hang-940-20261003/README.md), validado também no Cuphead/S926B com o visual5.

Esses temas não expandem automaticamente a milestone Cuphead. A entrada
vigente é [current-status](../current-status.md), não cada relatório antigo.
