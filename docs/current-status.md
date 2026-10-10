# Estado vigente do Quasar

Atualizado em 2026-10-06. Resumo de continuidade; marcos em
[PORT_STATUS](../PORT_STATUS.md). Resultados datados são snapshots de suas execuções.

**Ativo: [perf-restored](../packages/quasar940-adrenotools/perf-restored/README.md)**,
0001–0029 + 0033–0039. O usuário solicitou recolocar desempenho, mantendo
BCn/ASTC 0030–0032 e addons fora. 0024/ID e 0039/nome preservados.
Replay 36/113 e build Android PASS. Cuphead título/tutorial limpos em captura,
pacote confirmado em maps e gameplay correto relatado. Rollback29 falhou;
culpado individual entre 0030–0032 e validação ampla permanecem OPEN.
Nenhuma configuração FEX/contêiner alterada. Outros pacotes são histórico.

**RE2 DX11 (2026-10-09): [extensions250-r1](../packages/quasar940-adrenotools/extensions250-r1/README.md)**
= extensions250 + 0045. Some o erro de SRV BC7 e o jogo abre. As texturas BC4–BC7
seguem quebradas pela camada BCn antiga do Winlator vanilla, e o kill por RAM
também persiste. Camada 0003 PASS nas sondas, não instalada.
[Resultados](../data/devices/SM-S926B/2026-10-09-re2-bc7-srv-38/RESULTS.md).

**Trabalho anterior: [extensions250 candidato](../packages/quasar940-adrenotools/extensions250/README.md)**,
perf-restored + 0040–0044. ICD direto com **250 device extensions medidas**
no S926B, 227 pelo Wrapper. Sondas das novas PASS na GPU (direto e Wrapper),
220/220 readbacks idênticos ao perf-restored, host141/141. Jogos **NOT TESTED**.
`RADV_XCLIPSE_DISABLE_EXTENSIONS=batch250` ou `setprop debug.radv_xclipse_noext batch250`
volta à lista do extensions3. [Riscos e testes pendentes](../data/devices/SM-S926B/2026-10-06-vulkan-extensions-250/RESULTS.md).

**Etapa anterior: [extensions3 candidato](../packages/quasar940-adrenotools/extensions3/README.md)**,
perf-restored + 0040/0041/0042. Três acréscimos reais; ICD226 device/API1.4.363.
Barycentric NV/KHR passa nos controles GPU; host128/128. Regressores gráficos
executados, counters estáveis; byte-comparison/Wrapper final pendentes após
queda ADB. Cuphead candidato NOT TESTED e perfil ativo não promovido.
[Triagem e frente Wrapper](../quasar/docs/vulkan-extension-expansion.md).

## Base e pacotes

Mesa `26.3.0-devel` / `e1f3f372c4a661cd0e71a0cdafc4d469d56ecf35`.
Graphics usa **RADV → NIR → ACO**. O backend próprio NIR/XIR/Quasar continua
compute restrito, opt-in e fail-closed: [matriz](../quasar/docs/compute-matrix.md).

| Entrega | Composição e limite |
| --- | --- |
| Série consolidada | 0001–0022, alvo do verificador padrão |
| **extensions250 candidato** | Perf-restored + 0040–0044, replay41/121; ICD250/Wrapper227 medidos, sondas GPU e 220/220 readbacks PASS. Jogos pendentes; não é promoção do perfil ativo |
| **extensions3 candidato** | Perf-restored + 0040–0042, replay39/114; três extensões novas e barycentric GPU PASS. Wrapper final/readbacks/Cuphead pendentes, não é promoção do perfil ativo |
| **perf-restored ativo** | 0001–0029 + 0033–0039, desempenho/identidade mantidos e BCn/ASTC recentes fora. Cuphead título/tutorial limpos capturados; gameplay correto relatado. Não é validação exaustiva |
| rollback29 histórico | 0001–0029; FAIL visual relatado pelo usuário, substituído pelo pedido de restaurar desempenho |
| **v0.2.5-perf6-r2 experimental** | r1 + 0039, nome Xclipse 940 para camada BCn antiga por nome. Replay 39/114, A/B BC3/core 16384 errados→0, 24 pares BC1–BC3 exatos Samsung. Cuphead/r2 TESTED / FAIL visual; restante OPEN |
| cuphead-upload1 diagnostic | 0001–0039 + addon privado de upload BC3 1024×512, até quatro capturas CPU por processo. Captura de teste byte-exata; não um fix gráfico |
| **v0.2.5-perf6-r1 experimental** | perf6 (0001–0037) + 0038 lifecycle/concorrência/escopo ADPF. Replay 38/114, build, 25 contratos host e teste C no S926B PASS; GPU/jogo/FPS não revalidados |
| v0.2.5-perf2–perf6 experimental | 0033–0037 compilados. Perf6 original: Cuphead TESTED / FAIL visual no vanilla; ADPF corrigido no r1, seleção BCn por nome no r2 |
| **v0.2.5-geom8** | **geom7 + 0030/0031**; sondas BCn PASS; RDR2, no relato, sem diferença de visual/FPS frente ao lt2; esperas seguras preservadas |
| **v0.2.5-perf1 experimental** | Mesmo geom8, espera modo 2: RDR2 TESTED / FAIL (ERR_GFX_STATE relatado). Causa OPEN; não promover |
| **v0.2.5-astc1 experimental** | Geom8 + 0032, ASTC desligado por padrão. Sampling UNORM 940 4/4; transcode BC4/5/7 executa com erro lossy previsto. Qualidade não aprovada. Sessão RDR2 usou Wrapper BCn, não ASTC |
| v0.2.5-geom7 | 0026 scratch + 0027 PWS + 0028 lifetime + 0029 sem CP DMA prefetch; RDR2 18 min sem erro GPU no diagnóstico equivalente, visual/FPS ainda abertos |
| v0.2.3 / visual5 | Série + propostas 0023 (hang) e 0024 (BCn/driverID); Cuphead validado no S926B |
| **v0.2.5-geom2** | **visual5 + 0025 revisado**; sondas PASS; RDR2 local FAIL / ERR_GFX_STATE, causa OPEN |
| **v0.2.5-geom3 experimental** | **Mesmo ICD geom2 + camada BCn opt-in**; ZIP não ativa a camada sozinho. Estado compute 1260/1260; matriz final INCOMPLETE / jogos NOT TESTED |
| rdr2-diag1 / diag2 | Diag1 capturou hang/reset. Diag2 corrigiu o bloqueio do guard nos controles, mas no jogo os timeouts e 1–0 FPS persistiram; não fix do hang |
| rdr2-diag3 | Primeiro timeout e 65 blobs salvos; Quasar continua com hang. Controle 920 old aborta na abertura por opção SC desconhecida; comparação de gameplay INCOMPLETE |

Proposta fora da lista padrão não significa ausência do patch no ZIP.
[Build](../quasar/BUILDING.md) · [série](../quasar/radv-integration/mesa-26.3-devel/README.md) ·
[pacotes](../packages/quasar940-adrenotools/README.md).

## Trabalho ativo: extensões sem regredir a base

Próximo: Cuphead/RDR2/DX12 no extensions250; se quebrar, isolar com o knob
por nome, começando por NV_descriptor_pool_overallocation. Bloodborne no
Bachata-S4 (extensions2 não abre, relato): A/B com o knob reproduzindo a
lista do perf-restored e log de sessão do emulador.
Finalizar a comparação de arquivos já salvos no aparelho e os controles
Wrapper/APIs na build final; validar Cuphead antes de promoção. Implementar
mais somente com APIs/features/semântica reais: o inventário distingue três
novos anúncios, recursos já anunciados e gates ainda não comprovados.
Não retomar BCn/ASTC recentes nem substituir o Wrapper para inflar a lista.
[Evidência final disponível e reprodução](../data/devices/SM-S926B/2026-10-06-vulkan-extensions-37/RESULTS.md).

## Investigação anterior preservada: BCn e desempenho

**Cuphead/perf6, 2026-10-06:** o glitch retornou no Winlator vanilla; o log
confirma ID Samsung forçado, sem melhora. A biblioteca instalada não é a
do Ludashi: usa `is_xclipse(deviceName)` e carece do hook CopyBufferToImage2.
O nome Quasar MAGELLAN não contém Xclipse; BC1–BC3 caem na emulação legada.
0039 acrescenta a identidade real Xclipse 940, preservando 0024, shaders,
BCn interno e fixes GPU. A/B r1/r2 isolado reproduziu BC3/core wrong=16384→0;
24 pares nativos BC1–BC3 exatos Samsung, guards e seis contadores estáveis.
**Cuphead/r2 TESTED / FAIL visual** em duas aberturas. Log de formatos:
130 BC3 + uma BC1 nativas; o nome corrigido está efetivo, mas não basta.
BC3 1024×512 exato Samsung e A8 60/60 PASS não reproduzem o erro isoladamente.
A causa restante é **OPEN**; [captura de upload real](../data/devices/SM-S926B/2026-10-06-cuphead-upload-36/RESULTS.md)
é diagnóstico, não solução.
[Causa, evidência e entrega](../data/devices/SM-S926B/2026-10-06-cuphead-name-35/RESULTS.md).

**Revisão de 2026-10-06:** o perf6 não estava comprovadamente sem bugs. O
[0038](../quasar/radv-integration/mesa-26.3-devel/adpf-lifecycle-20261006/README.md)
fecha o helper/sessão ADPF no último DestroyDevice, protege a inicialização e
timestamps, permite recriação e restringe o hook ao 940. O C real passou
12.800 chamadas concorrentes no S926B com serviço simulado, sem submit/GPU.
Não é prova de ganho de FPS ou fix do ERR_GFX_STATE.
[Evidência e pacote](../data/devices/SM-S926B/2026-10-06-perf6-audit-34/RESULTS.md).

O candidato mantém waits modo 1, CBFLUSH all, DELAY_ALU=0 e ASTC off.
`HANG_WA=2`, CBFLUSH meta/off e DELAY_ALU=1 continuam A/B não promovidos.
0035 corrige a ausência de dreno no ramo PWS do modo 2; isso não prova que
explica o erro do perf1, cujo primeiro VkResult causal não foi capturado.
0037 torna MEMGUARD visível; não prova OOM naquele erro.

Os logs de outubro sugerem limite em cadeia CPU/Wine/FEX e clocks baixos,
mas amostragem/CPU agregado ocioso não excluem gargalo de uma thread nem
custos do driver. [Mapa com classificações](investigations/rdr2-vulkan/performance-map-20261006.md).
Há um OOM Java do launcher comprovado com trace:vulkan (~5.200 linhas/s);
é assinatura distinta de hang SGPU e do diálogo gfx sem VkResult.
Contrato de 227 extensões, CTS, defeito de estado de rasterização conservativa
registrado no 0035 e regressões GPU do candidato continuam abertos.

[0030/0031](../quasar/radv-integration/mesa-26.3-devel/bcn-decode-20261005/README.md):
upload BCn chamava decoder ETC2; carriers BC4/5/7 eram incorretos/com perda;
cópia de blocos usava extent errado. Correções isoladas passaram no S926B:
**540/540 casos** (276 emulados CPU, 264 nativos byte-exatos Samsung),
geometria 10/10, contadores GPU sem mudança. Mais memória em BC5/BC7 é custo
da decodificação exata; não ocultar com carriers lossy.

Regressão histórica: 219/220 arquivos idênticos; a prancha `tex_bc` agora
preenche seis formatos antes sem suporte. Oito células nativas intactas;
opt-out recupera o arquivo antigo exato. Gabarito antigo não foi alterado.
[Evidência](../data/devices/SM-S926B/2026-10-05-bcn-0030-28/RESULTS.md).

[Revisão de FPS](../data/devices/SM-S926B/2026-10-05-performance-0031-29/RESULTS.md):
logs mostram pressão de memória, não perfil suficiente para atribuir 20 FPS.
0031 reduz tempo do decoder BC4/BC5 na sonda; BC7 sem ganho claro. Esperas
por draw têm custo medido; modo 2 experimental corta ~65% em uma sonda de
256 draws. **Não extrapolar para FPS.** Geom8 continua modo 1; perf1 é A/B
separado, agora TESTED / FAIL no relato do RDR2. Grow-test suspenso continua suspenso.

**Resultado do usuário:** geom8≈lt2 em FPS/visual; perf1 reproduziu o erro gfx.
[Logs salvos e limites](../data/devices/SM-S926B/2026-10-05-rdr2-benchmark-geom8-perf1-30/RESULTS.md).
**Lt2 teve mais FPS que geom7** no relato anterior:
[revisão](investigations/rdr2-vulkan/geom7-vs-lt2.md) encontrou guard de
materialização diferente. Causa do diferencial de FPS ainda OPEN; não mudar
os artifacts/configurações no meio de um A/B nem executar sondas em paralelo.

**ASTC atual:** [0032](../quasar/radv-integration/mesa-26.3-devel/bcn-astc-20261005/README.md)
adapta código de Lee Gao, sem substituir o Wrapper. Decode+encode fundidos,
planos coerentes, swizzles RG e alfa independentes. Oráculo Arm passa, mas o
corpus adversarial mostra perda grande em BC7; default não foi promovido.
Sampling 133/UNORM recebeu controle 4/4 no 940; 161/sRGB e outras combinações
não foram validados. Transcode BC4/5/7 produz a perda prevista, sem contador novo;
não acelera claramente os uploads. Port integral
BC4–BC7 ASTC continua parcial: HDR/SNORM corretos não são achatados para RGBA8.
[Pesquisa](references/bcn-astc-transcode.md) · [evidência](../data/devices/SM-S926B/2026-10-05-astc-port-31/RESULTS.md).

[Validação nativa ASTC](../data/devices/SM-S926B/2026-10-05-astc-device-32/RESULTS.md):
RDR2 testado com astc1 **sem as flags ASTC**, com `WRAPPER_EMULATE_BCN=3`.
Não interpretar seus artefatos como falha do transcode nem como validação do BC interno.

## Geometria e capabilities preservadas (0025)

O 940 permanece classificado como GFX10_3 no port, mas os caminhos exercitados
do geometry engine exigem tratamento GFX11: NGG, streamout, contadores em
memória e ponteiros de rings HS/GS. O 0025 seleciona esses caminhos e wave32
nos estágios de geometria; não converte todo o dispositivo em GFX11.

- **PROVEN nas sondas:** XFB/resume, GS simples, tessellation simples/com XFB,
  tess+GS pequeno, DrawAuto e queries exercitadas. DXVK/P7.2: **9/9 PASS**.
- Geometria: **10/10 PASS**, sem mudança nos contadores GPU completos; visual5
  tinha 0/10, com mudança de contadores em oito casos. Stock pula `primgen`
  por ausência da extensão; nesse caso o controle é o gabarito, não o stock.
- Regressão: **220/220 iguais à referência Quasar 0019**, além dos controles
  de triângulo/imports/AHB/memória registrados. Não significa 220/220 Samsung:
  a comparação histórica contra Samsung é 210/220.
- **PROVEN nas sondas:** dois streams em wave32 e tess+GS instanciado grande
  corrigidos com base LDS alinhada a 8 bytes. Cada caso e `gs_render` passaram
  em 20 repetições, preservando wave32.
- Vulkan **1.4.363** medido no ICD direto e no Wrapper com/sem camada BCn.
  **227 extensões OPEN:** ICD 223, Wrapper Ludashi 209; listas diferentes,
  sem promessa de capabilities uniformes em wrappers de terceiros.
- **NOT TESTED:** demais jogos/FPS nesta rodada, mesh/task, DX12 e Vulkan em geral, CTS.
  RDR2/Vulkan foi testado localmente e falhou; não recebe PASS das sondas.

`RADV_XCLIPSE_GE_WAVE64=1` é **controle diagnóstico, não fallback seguro**:
não é necessário nos dois streams corrigidos; GS com rasterização pode voltar a travar.
Não recomendar como configuração geral de jogos.

[Causas, arquivos e limites do 0025](../quasar/radv-integration/mesa-26.3-devel/geometry-ngg-only-20261004/README.md) ·
[evidência e logs](../data/devices/SM-S926B/2026-10-04-geometry-0025-closure-16/RESULTS.md).

## Resultados anteriores preservados

**0.2.3 Cuphead visual: causa PROVEN, resolvido no pacote visual5.** A camada
BCn antiga troca BC3 por RGBA8, mas deixa o upload `CopyBufferToImage2` passar
sem descompressão. O 0024 reporta driverID Samsung sob o Wrapper para manter
BC1–BC3 nativos, como no stock. O jogo ficou correto no Ludashi de fábrica;
220/220 preservados. [Resultado](../data/devices/SM-S926B/2026-10-03-cuphead-bcn-layer-14/RESULTS.md).

**Hang:** 0023 é workaround de partial flush, não causa física isolada.
Há nove minutos de GTA SA/S721B no relato do colaborador e cerca de seis
minutos de Cuphead/S926B com visual5, sem DEVICE_LOST e sem diag6.
Essas janelas não comprovam estabilidade ilimitada nem validam o geom2 em jogos.
Diag6 e visual1–4 são instrumentos históricos da investigação.

**0.2.4:** o roadmap registra relato do usuário de que os jogos previstos
funcionaram com o ID Samsung. Isso não é cobertura nativa completa: BC4–BC7
e o alias KHR da camada antiga continuam limites separados.
[Investigação Cuphead](investigations/cuphead-0.2.3/README.md) · [roadmap](../ROADMAP.md).

## Continuidade e manutenção

**Revisão prioritária BC1–BC3 (2026-10-04):** **120/120 pares exatos contra
Samsung com a camada original do Ludashi**, após retorno do ADB. BC1 RGB/RGBA,
BC2/BC3 UNORM/sRGB; tight/padded/mip/offset/tiny; uploads legacy/core/KHR.
Guards intactos, contadores GPU completos sem incremento. 0024 preservado;
não surgiu evidência para alterar o decode nativo. Sem alteração do launcher/
ZIP/driver. Não significa CTS, cobertura de todo BCn ou correção do RDR2.
[Fechamento e limites](../data/devices/SM-S926B/2026-10-04-bcn-native-closure-18/RESULTS.md).
O [hardening extra da camada](../packages/bcn-layer/EXPERIMENTAL.md)
fica **experimental, não promovido**, sem mudar os limites de produção BC4–BC7.
Por pedido do usuário, o [geom3](../packages/quasar940-adrenotools/geom3/README.md)
inclui o candidato num companion separado; uma cópia privada foi preparada no
Ludashi, sem trocar a original nem alterar configs globais. **1260/1260** no
fixture final de estado compute e **7/7 CPU staging**. Matriz final interrompida
pela desconexão ADB após 36 casos nativos: **BC4–BC7 finais NOT PROVEN**, sem
controle Samsung pareado nesta revisão. Jogos/220 com a camada NOT TESTED.
ZIP em Downloads no PC; envio ao telefone pendente da reconexão.
[Evidência geom3](../data/devices/SM-S926B/2026-10-04-geom3-bcn-19/RESULTS.md).

Canônico: `C:/Users/usuario/Documents/Quasar`. O mirror
`C:/Users/usuario/Documents/ChatGPT/quasar` é junction para o mesmo checkout;
código, docs e Git são os mesmos. Não criar sincronização por cópia.

A rodada de geometria corrigiu o alinhamento LDS e executou sondas/regressões nativas.
Não alterou configurações de launcher; o geom2 foi entregue sem instalação automática.

**Relato externo repassado pelo usuário:** RDR2 retorna `ERR_GFX_STATE` no
geom1 e no geom2, em Vulkan, **em outro aparelho**, não no S926B conectado.
Geom2 rodou por mais tempo, mas ainda falhou: **FAIL relatado, causa OPEN**.
Modelo, duração exata e log causal não fornecidos. Maior duração não prova
correção ou relação causal com o alinhamento LDS. Logs externos indisponíveis.
[Revisão estática do caminho Vulkan/GFX](investigations/rdr2-vulkan/README.md)
preservada. **Reprodução local posterior:** geom2/S926B falhou após as
cutscenes do primeiro save; diag1 capturou CS 9037 pendente, GTO=1→2,
reset do contexto e DEVICE_LOST. Não houve page fault novo registrado.
O diag2 é A/B estreito do guard do winsys; timeouts e 1–0 FPS persistiram,
mesmo sem a janela GFX relatada. Há um page fault posterior coincidente com
VA de preâmbulo destruído enquanto referenciado; lifetime SUPPORTED,
causa inicial OPEN. Reproducer de crescimento de scratch suspenso:
tentativa INCOMPLETE, seguida de reboot confirmado, sem logs que provem
execução ou causa. Inspeção posterior sem dispatch preservou contadores
zerados; [lifetime e ABI de scratch](../data/devices/SM-S926B/2026-10-05-rdr2-sync-ab-21/kernel-lifetime-review.md)
continuam hipóteses, não fixes do jogo.
[Captura causal e limites](../data/devices/SM-S926B/2026-10-05-rdr2-diag1-20/RESULTS.md).
Não é investigação DXVK.
[Mapa](repository-layout.md) · [índice](README.md) ·
[histórico](../archive/documentation/status/current-status-through-2026-10-02.md).
