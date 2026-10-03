# P7.2 — compatibilidade DX9/DX10/DX11 e DXVK no Xclipse 940

> Histórico integral arquivado em 2026-10-03; [estado vigente](../../../docs/current-status.md).

**Atualização vigente: Cuphead0022 FAIL; hang não resolvido.**
Diag6-hang separado, validado em controles nativos, captura mainIB/trace GPU,
SPIR-V/NIR/programaACO/prolog/descriptors/registradores; serializa/aborta ao
detectar hang. Pode mudar timing/FPS, não é melhoria de compatibilidade provada.
220/220/AHB/memória preservados, GTO215 estável. Jogos diag6 TESTED:
Cuphead passou do ponto de hang e GTA SA rodou no Ludashi pelo relato;
STAT161,210s/83,129s sem FAULT/STALL/GTO novo. GTA GameNative progride220,400s,
Usuário relata visual apenas no Ludashi, não no GTA/GameNative. RESOURCE_TYPE
auto/cache1 versus opaque/0 e Proton/DXVK distintos; FPS não medido, causa OPEN.
Não é fix de produção; efeito HANG não isolado. Diag7-split host replay PASS,
compile/GPU/game NOT TESTED e sem ZIP enviado.
ZIPdiag6 no Download do telefone, hash conferido. Produção22 restaurada/idêntica.
Sem avail/UF0/timeout maior, sem mudanças de configs/cache.
[Resultados atuais](../../../data/devices/SM-S926B/2026-10-02-gpu-report-12/RESULTS.md).
As atualizações seguintes são snapshots históricos.

**Vigente: produção0001–0022; estabilidade dos jogos continua pendente.**
0022 usa desc_gfx_level nas duas tabelas de vertex input/prolog. Teste GPL real
(quatro libraries+link) e dynamic que dão frame preto no0021 agora passam,
Samsung controle PASS; seis casos com1/512 draws, wrong=0/guardas=0.
220/220=0019, AHB14/14/imports/memória preservados, GTO214/GPF0.
Cuphead0021 habilita GPL no log; uso no draw causador do TDR ainda UNKNOWN.
**Cuphead0022 TESTED / FAIL**: SO conferido, fence GFX presa antes de
DEVICE_LOST18:15:05.242, GTO214→215/GPF0. **GTA0022 NOT TESTED**.
Hang do Cuphead não resolvido; não promover o PASS nativo a estabilidade de jogo.
Diag5-prolog separado tem eventos de prolog/clock corrigido/reset durante stall,
sem avail/UF0. Build/replay PASS, device/GPU/game NOT TESTED: ADB desconectou.
[Evidência atual](../../../data/devices/SM-S926B/2026-10-02-vertex-prolog-11/RESULTS.md).
As atualizações seguintes são snapshots históricos.

**Vigente, 2026-10-02: produção 0001–0021.** Cuphead 0020 confirmou
corrupção visual e DEVICE_LOST: fence GFX travada primeiro, GTO +1/GPF=0.
0021 corrige o guard `no_delay_alu` no ACO; não é fix de jogo confirmado.
14 compute PASS, ABI 9/3/0, P6 35/2/0, 220/220 gráficos preservados.
Samsung/0020/0021: 534 readbacks de layout com/sem Wrapper PASS, 120 checks
AHB PASS. Esses probes não reproduzem o artefato; cobertura de jogo OPEN.
Cuphead0021 visual/gameplay **TESTED / FAIL**: SO correto, fences GFX presas,
DEVICE_LOST, GTO213→214/GPF0; 67,902 s header→loss contra108,859 no 0020.
Visual não resolvido pelo relato. Não é controle do mesmo tempo de gameplay.
GTA0021 NOT TESTED; XFB continua FAIL/não repetido.
ZIP 0.2.1 entregue; sem addons ou mudanças de configuração/cache.
[Resultados atuais](../../../data/devices/SM-S926B/2026-10-02-visual-delay-10/RESULTS.md).
As atualizações abaixo são snapshots históricos, não o estado vigente.

**Vigente, 2026-10-02: produção 0001–0020.** Corrigido o scheduler ACO que
ignorava `has_vopd=false`. Os quatro casos imagem/texel antes FAIL padrão
agora **PASS no padrão**, sem forçar wave64. Os sete casos compute passaram
em padrão e wave64, com zero erros/guardas e GTO estável; imageStore agora
também tem readback dos dois texels. XFB continua FAIL e causou timeout nesta
rodada; XFB resume não foi repetido. Graphics 220/220, AHB 14/14 e matrizes
ABI/P6 preservadas. **Cuphead/GTA com 0020 NOT TESTED**, corrupção OPEN.
ZIP 0.2.0 entregue, sem addons; não é declaração de compatibilidade global.
[Evidência atual](../../../data/devices/SM-S926B/2026-10-02-vopd-fix-09/RESULTS.md).
As matrizes e parágrafos abaixo preservam os snapshots anteriores.

**Vigente: 0019 + diag2.** Cuphead diag1 TESTED / FAIL: primeiro erro
sync.materialize ETIME ~5,08 s; corrupção constante pelo relato. Pressão de
memória observada, mas leak/causa do hang OPEN. Native Wrapper + camada BCn
explícita crashava por pool esgotado reportado como fragmentação/set nulo.
0019 corrige isso, cleanup e arena; 4 rodadas/40 readbacks/256 MiB PASS.
220/220 contra 0018 e 210/220 stock, AHB/imports preservados.
**Esse crash CPU não é o timeout GPU do jogo.** 0019/diag2 gameplay/visual
NOT TESTED nesta entrega; ZIP completo enviado ao telefone para próximo A/B.
Nenhum resultado TF/compute image/wave32 anterior promovido por esse fix.
[Evidência vigente](../../../data/devices/SM-S926B/2026-10-01-cuphead-pool-06/RESULTS.md).
Os parágrafos seguintes são snapshots das rodadas anteriores.

**Últimos jogos no Ludashi / S926B:** Cuphead DX11/x64 e GTA DX9/x86 com
0018 iniciam, mas há corrupção e device loss nos dois. Stock sem loss na
janela e sem corrupção pelo relato. Runtimes Proton 11/DXVK 2.3.x, auto/BCn=3
confirmados; não idênticos ao GameNative. Causa comum OPEN, não bitness-only.
Diag1 não testado nos jogos; preservar configurações Ludashi para sua coleta.
[A/B por PID, screenshots e limites](../../../data/devices/SM-S926B/2026-10-01-winlator-games-05/RESULTS.md).

**Última rodada, diag1:** GTA SA / 0018 também FAIL com opaque/off confirmado,
12,082 s após reset. Causa OPEN. Addon de primeira falha em pacote separado
Quasar-v0.1.8-diag1: ring 256, raw result/errno/duração, sync/IBs/device loss
em stderr/logcat, ligado por padrão. Compilação/replay/parser e logger CPU/
coletor no S926B PASS; execução ICD/GTA **NOT TESTED**, sem fix de gameplay.
Não muda os resultados/caps de P7.2 nem a série de produção 0001–0018.
[Instrumentação, coleta e limites](../../../data/devices/SM-S926B/2026-10-01-gta-diag1-04/RESULTS.md).

**Atualização 0018, 2026-10-01:** import FD na janela GPU 32-bit corrigido,
com descriptor heap importado executado no S926B. Matriz nativa de sets e
descriptor buffers: 13 PASS/1 SKIP (inclui controles Samsung). Regressão
220/220 contra 0017, 210/220 stock; P7.2 mantém 3/9 padrão e 7/9 wave64.
**GTA SA continua FAIL** com 0018: descriptorBuffer=1 e =0 confirmado.
Off sozinho não resolve. Auto × opaque foi coletado depois e também falhou.
Série atual 0001–0018; a auditoria inicial abaixo usou 0016.
[Evidência atual](../../../data/devices/SM-S926B/2026-10-01-gta-import-va32-03/RESULTS.md).

Atualizado em 2026-10-01. **Auditoria nativa de 64 bits executada no SM-S926B;
compatibilidade completa continua OPEN.** 32 bits, WoW64 e sua investigação de
memória importada estão adiados por pedido do usuário. Nenhum patch do ICD nem
do compilador Quasar foi alterado nesta etapa.

Depois, o usuário solicitou integrar o fix p71e de Soula. **0017 integrado e
validado no S926B**, preservando nosso 0016/RMILAYOUT=1: política FD/AHB/opaque,
GPU transfers e regressão passaram. Os probes desta auditoria foram rerodados:
padrão 3/9, wave64 7/9, mesmos limites. Nessa sessão nativa não foram
medidos jogos/auto real do Wrapper; API sozinha não prova FPS.
[Fix e regressão](../../../data/devices/SM-S926B/2026-10-01-p71f-memory-fix-01/RESULTS.md).

**Confirmação posterior, PR #4:** TestD3D x86/DX9 no S721B passou de 1,6 a
55–60 fps em `auto`, com p71e original, Proton 10 ARM64EC e DXVK 2.7.1.
O ganho é atribuído ao fix de memória portado no 0017, não a uma correção de
TF/imagens nem a suporte nativo ao DXVK inteiro. Fonte original disponível,
com diferenças pontuais. [Escopo e comparação](../../../quasar/docs/p71e-source-review-20261001.md).

**GTA SA posterior, S926B: TESTED / FAIL.** Proton 10 ARM64EC-2, DXVK
2.7.1 GPLAsync, 0017/r2 em auto: imagem 3D inicial, depois frames zeram
com áudio/processo vivos. DXVK info confirma device loss em dois lançamentos.
Samsung capturado mantém frames após reset D3D9, sem loss na janela;
erro XServer/Present também existe no stock. Descriptor buffers estão
ativos no Quasar, não no Samsung; na rodada posterior com 0018, desligar
só essa feature também falhou. Sem causa primária fechada; o 0018 corrige
um bug nativo de import, não comprovadamente este hang.
[Diagnóstico A/B](../../../data/devices/SM-S926B/2026-10-01-gta-sa-dxvk-info-02/RESULTS.md).

Base: Mesa `26.3.0-devel` `e1f3f372c4a661cd0e71a0cdafc4d469d56ecf35`,
série 0001–0016, Android 16, testes via ADB como shell, sem root.
[Resultados e comandos](../../../data/devices/SM-S926B/2026-10-01-p72-dxvk-audit-01/RESULTS.md).

## 1. Não confundir os caminhos

O Nível 1 usa a API Vulkan nativa: stock Samsung ou ICD Quasar/RADV, com ACO.
Os novos probes também usam esse caminho. `RADV_QUASAR_INSTALL` fica desligado.
O backend Quasar restrito é verificado separadamente pelas matrizes ABI/P6.

O Nível 2 histórico usa DXVK/vkd3d/Zink **através do Wrapper GameNative e
adrenotools**, no SM-S721B. Isso não prova que o ICD nativo sozinho satisfaz
um DXVK upstream arbitrário, nem que essa mesma aplicação já foi executada no
SM-S926B. Nesta auditoria nativa a versão embutida ainda não era conhecida;
na reprodução posterior de GTA SA, o runtime identificou
`v2.7.1-1-gplasync` x86. Não implica identidade de fonte com upstream v2.7.1.

## 2. Requisitos presos a versões reais

O comparador extrai os requisitos obrigatórios de `dxvk_device_info.cpp`, os
aliases de feature structs do registro Vulkan e `MaxTotalPushDataSize` de
`dxvk_limits.h`. O resultado detalhado, com linha de origem de cada campo, está
em [audit.json](../../../data/devices/SM-S926B/2026-10-01-p72-dxvk-audit-01/audit.json).
É uma verificação de anúncio, não execução de DXVK ou CTS.

| DXVK oficial | Requisitos anunciados ausentes no Quasar nativo | Ausentes no stock nativo |
| --- | --- | --- |
| [v2.7.1 / c3dd74be](https://github.com/doitsujin/dxvk/blob/c3dd74be6baec53786d4e064a572185b70347a17/src/dxvk/dxvk_device_info.cpp) | `textureCompressionBC`, `VK_KHR_swapchain` | BC, push constants ≥256 (stock=128), `maintenance5` |
| [v3.1.1 / b1a1c99a](https://github.com/doitsujin/dxvk/blob/b1a1c99ab52b687cf950d62c88bc2fa316b41663/src/dxvk/dxvk_device_info.cpp) | BC, `VK_KHR_swapchain` | BC, push constants ≥256, `VK_KHR_load_store_op_none`, `maintenance5`, `maintenance6` |

Também foi lido o código das linhas antigas, sem tratá-las como equivalentes
às atuais: [D3D9 v1.10.3](https://github.com/doitsujin/dxvk/blob/v1.10.3/src/d3d9/d3d9_device.cpp)
solicita BC; [D3D11 v1.10.3](https://github.com/doitsujin/dxvk/blob/v1.10.3/src/d3d11/d3d11_device.cpp)
exige transform feedback e geometry streams a partir de FL10_0;
[D3D11 v2.3.1](https://github.com/doitsujin/dxvk/blob/v2.3.1/src/d3d11/d3d11_device.cpp)
também usa BC e stream output. Nas linhas novas, o TF é opcional no backend
genérico de DXVK, mas isso não o torna dispensável para aplicações D3D que
usam stream output.

BC1–BC3 têm formatos amostráveis nos dois drivers; BC4–BC7 não têm features de
formato na configuração padrão. Logo `textureCompressionBC=0` é honesto.
Ligar o anúncio para satisfazer DXVK sem provar a emulação não resolve.
A emulação de BC no caminho Wrapper é histórica; não foi revalidada aqui.

O ICD específico auditado não anuncia `VK_KHR_surface`,
`VK_KHR_android_surface` nem `VK_KHR_swapchain`. A coleta final enumera as
extensões de instância e ativa surface/Android quando disponíveis; não é apenas um esquecimento
de ativar `KHR_surface`. `radv_instance.c:203` condiciona as extensões de WSI
a `RADV_USE_WSI_PLATFORM`; o build Android-stub atual não as expõe.
`EXT_headless_surface` é anunciado separadamente, sem provar apresentação.
Isso é um limite **do build nativo**, não invalida a apresentação intermediada
pelo Wrapper já medida no S721B.

## 3. Matriz de execução e anúncio

`SUPPORTED` abaixo significa somente o caso/combinação especificado passou.
`EMULATED` identifica um caminho intermediado, com a origem da evidência.
`ADVERTISED_BUT_UNVERIFIED` não promove o anúncio a suporte; um `FAIL` medido
é destacado separadamente. `UNSUPPORTED` descreve a API/configuração atual,
não a capacidade física definitiva do silício. `NOT TESTED` é um estado de
cobertura, não sinônimo de ausência de suporte.

| Área relevante | Uso DX9 / DX10 / DX11 | Estado Quasar nativo | Evidência / limite |
| --- | --- | --- | --- |
| Texturas, samplers, mipmaps | todos | SUPPORTED, subconjunto Nível 1 | 57 cenas; BC somente 1–3, aniso tem diferença conhecida |
| RTs, MRT, blending, sRGB | todos; MRT conforme feature level | SUPPORTED, subconjunto Nível 1 | formatos e combinações medidos, não todos os possíveis |
| Depth/stencil | todos | SUPPORTED para D16/D32/D32S8/S8; D24/X8D24 UNSUPPORTED | D24/X8D24 pulados também pelo stock; fallback D3D não executado aqui |
| MSAA | todos | SUPPORTED 2×/4× nos casos testados; 8× UNSUPPORTED | sample shading/resolve RGB565 têm diferenças conhecidas |
| Vertex/index/instancing | todos | SUPPORTED, subconjunto | indexed16/32, restart, topologias e instancing do Nível 1 |
| Draw indirect | DX10/11 | SUPPORTED, subconjunto | `draw_indirect`; indexed-indirect/multi-draw combinations NOT TESTED |
| Copies, clear, blit, mipgen | todos | SUPPORTED, subconjunto | readbacks comparados, diferenças conhecidas fora de regressão |
| Stream output / transform feedback | DX10/11 | ADVERTISED_BUT_UNVERIFIED **+ execução FAIL** | capture de 8 vértices e resume para 12 falham; stock passa |
| Geometry streams, GS/tessellation | DX10/11 | ADVERTISED_BUT_UNVERIFIED | geometryStreams não foi exercitado; nenhuma prova completa de GS/tess nesta rodada |
| Robustness2, SSBO OOB | principalmente DX11 / backend DXVK | SUPPORTED, caso testado | descriptor range=16, 32 invocações, cargas OOB zero, stores OOB descartados, guardas intactas |
| Null SSBO | backend DXVK | SUPPORTED, caso testado | load retorna zero, store não altera as guardas |
| Robust image/texel + null image | DX11 / compute | ADVERTISED_BUT_UNVERIFIED **+ execução FAIL padrão** | quatro casos R32_UINT/2D passam com wave64 exigida; caminho padrão falha |
| UBO/SSBO dynamic offsets | todos | SUPPORTED, caso testado com ACO | offset=256, sete buffers, resultado exato; não é suporte no backend Quasar |
| SSBO descriptor array não uniforme | DX10/11 | SUPPORTED, caso testado com ACO | quatro slots, 64 invocações, `i & 3`, guardas intactas |
| Dispatch indirect + transfer barrier | DX11 | SUPPORTED, caso testado | args escritos pela GPU via update, barreira, dispatch, readback |
| Update-after-bind / partially bound / runtime arrays | DXVK moderno | ADVERTISED_BUT_UNVERIFIED | o probe usa array fixo totalmente preenchido; não prova essas três features |
| Descriptor buffers | DXVK 2.7.1 / Wrapper | ADVERTISED_BUT_UNVERIFIED | DXVK ativa no Quasar (1), não no Samsung (0); GTA SA perde o device, mas causalidade NOT PROVEN; array P7.2 não testa esta API |
| Pipeline libraries / dynamic rendering / extended dynamic state | DXVK conforme versão | ADVERTISED_BUT_UNVERIFIED | estados tradicionais do Nível 1 não exercitam GPL ou todas as extensões |
| Synchronization2 / timeline / BDA / atomics | DXVK conforme caminho | ADVERTISED_BUT_UNVERIFIED | as barreiras usadas nos probes são da API tradicional, não synchronization2 |
| Memória nativa host-visible/device-local | todos | SUPPORTED, operações medidas | heaps/tipos coletados; map, submit, queue idle e readback dos probes |
| External/imported memory | interoperabilidade | ADVERTISED_BUT_UNVERIFIED nesta rodada | histórico AHB separado; sem nova alegação de performance/import neste P7.2 |
| Política p71e / 0017 para memória x86 em auto | Wrapper GameNative | PROVEN nos escopos registrados | p71e original: TestD3D x86 55–60 fps no S721B; 0017: API/GPU no S926B; GTA SA inicia mas congela, não é PASS de gameplay |
| Cuphead DX11/x64 e GTA DX9/x86 no Winlator Ludashi | Wrapper / Proton 11 / DXVK 2.3.x | TESTED / FAIL de estabilidade/corrupção no S926B com 0018 | ambos iniciam; device loss nos dois; stock sem loss na janela, sem artefatos pelo relato; diag1 NOT TESTED |
| WSI Android direto | todos | UNSUPPORTED neste build | surface/swapchain não anunciados; GameNative apresenta por outra camada |
| BC completo / apresentação no Wrapper | todos | EMULATED / escopo limitado | Nível 2 no S721B; GTA SA no S926B com DXVK GPLAsync 2.7.1 inicia e perde o device; BCn completo não isolado |

Não existe PASS global de `VK_EXT_robustness2` ou de descriptor indexing. As
coleções JSON mantêm campos anunciados como não provados; a evidência scoped
de execução fica na matriz de probes.

## 4. Dois defeitos reproduzidos e onde investigar

**TF:** `xfb`/`xfb_resume` no Quasar concluem a submissão, mas não escrevem os
vértices, o contador fica zero e a consulta retorna `VK_NOT_READY` após queue
idle. Stock retorna 8/8 na consulta e 128/192 bytes. O runner final não usa
`VK_QUERY_RESULT_WAIT_BIT`: o timeout exploratório era a espera dessa consulta,
não evidência de hang de GPU. Ambos os casos foram repetidos em três coortes.

Leitura estática do Mesa aplicado: `radv_CmdBeginTransformFeedback2EXT`
(`radv_cmd_buffer.c:17355`) decide entre VGT legado/GDS usando `info.gfx_level`;
a reserva de GDS OA (`:9416`) também usa esse nível. No 940 ele é mascarado
como GFX10_3, enquanto o shader core é GFX11. **Hipótese de fronteira híbrida,
não causa demonstrada nem autorização para trocar tudo por GFX11.** Próximo:
capturar streamout/query stock e Quasar com o reproducer mínimo.

**Imagens em compute:** `robust_texel`, `null_texel`, `robust_image` e
`null_image` deixam as 32 palavras de saída em `0xa5a5a5a5` no padrão; com
`VkPipelineShaderStageRequiredSubgroupSizeCreateInfo(requiredSubgroupSize=64)`
todos passam. O mesmo shader com modo via push constant é usado nos dois
lados. Um teste exploratório de modo constante também falhou sem wave64:
não basta atribuir a falha ao branch sobre push constant.

`radv_shader.c:422` seleciona wave32 para grupos locais ≤32, apesar de
`cs_wave_size=64` em `radv_physical_device.c:3212`. Isso torna a seleção de
wave uma pista concreta. A correlação está provada; a instrução/configuração
exata responsável ainda não. Não foi instalado um force-wave64 global.
As imagens em fragment shader do Nível 1 continuam passando; este achado é
de **compute ACO com local_size=1**, não uma regressão geral de texturas.
O probe emite imageStore, mas só valida o load no SSBO de saída: image writeback
completo e image atomics continuam NOT TESTED.

## 5. Regressão e critério de saída

| Comparação / teste | Resultado |
| --- | --- |
| Quasar 0016 × Samsung stock | **210/220**; mesmas dez diferenças históricas |
| Quasar anterior (0001–0015) × rodada atual 0016 | **220/220** |
| stock × segunda rodada stock | **220/220** |
| Triângulo, stock / Quasar 0016 | **10/10 / 10/10**, wrong=0, guard=0 |
| ABI / P6 originais | **9/3/0 / 35/2/0**; sem regressão |

O 220/220 do patch 0016 era equivalência **entre ICDs**, não correção das dez
diferenças contra stock. Não se misturam 57 cenas com 220 imagens/resultados:
52 cenas executam e cinco são SKIP por capacidade nos dois drivers.

A coleta e a primeira auditoria estão concluídas. P7.2 de compatibilidade
permanece OPEN: corrigir/provar TF e o compute-image padrão, testar os demais
caminhos anunciados efetivamente usados, identificar o DXVK do Wrapper e medir
workloads DX9/10/11 de 64 bits no S926B. O S721B não estava conectado: a evidência
dele é histórica, não uma nova regressão. Não ampliar o compilador Quasar para
contornar esses defeitos do caminho RADV/ACO.
