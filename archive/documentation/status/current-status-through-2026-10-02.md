# Quasar — estado atual

> Documento histórico preservado na reorganização de 2026-10-03.
> Para o estado vigente, consultar [estado atual](../../../docs/current-status.md).

Atualizado em 2026-10-02. Este é o índice vigente; documentos com data no nome
são snapshots históricos e preservam o estado conhecido quando foram escritos.
O detalhe por marco está em [`../PORT_STATUS.md`](../../../status/PORT_STATUS.md).

Workspace canônico `C:/Users/usuario/Documents/Quasar`; o caminho
`C:/Users/usuario/Documents/ChatGPT/quasar`, ausente no início da rodada,
foi restaurado como junction para o canônico. Ambos acessam os mesmos
arquivos/Git, portanto documentos e código ficam alinhados automaticamente.

## Cuphead: avail e diag4 sem user fence ainda têm TDR

### Atualização vigente — diag6, captura GPU para corrigir o hang

**Cuphead0022 TESTED / FAIL; hang não resolvido.** Fences GFX presas antes de
DEVICE_LOST, GTO214→215/GPF0, driver correto. Não havia probes junto do jogo.
Produção0001–0022 preservada, fonte/build restaurados e SO idêntico.
Diag5 CPU/native agora PASS, game NOT TESTED. **Diag6-hang** separado liga
trace/report RADV por default: breadcrumbs/mainIB, SPIR-V/NIR/programaACO,
prolog/descriptors/registradores e address bindings. Serializa submits/aborta
no hang, podendo mudar timing/FPS ou esconder corrida: não é correção.
Snapshot positivo não-hang/logger/vertex/dependência finita/220readbacks/AHB/memória
PASS, GTO215 estável; replay22+3/112,39 testes host PASS.
Sem avail/UF0/timeout maior; sem wave/PC real ou machine disassembly.
ZIP **AMD_RADV_Quasar_v0.2.2_diag6.zip** no Download do telefone, hash conferido;
usuário selecionou o pacote. Configs/cache não alterados por nós.
**Diag6 TESTED**: usuário passou do ponto de hang no Cuphead e relata GTA SA
funcionando no Ludashi. STAT mostra progresso161,210s/83,129s, sem FAULT/STALL,
GTO215/GPF0. GTA GameNative também progrediu220,400s; rodada concluída pelo usuário.
São janelas de captura, não tempos de gameplay nem prova de estabilidade longa.
Usuário confirma visual corrompido só no Ludashi; GTA/GameNative sem artefato.
ENV: Ludashi resourceauto/cache1, GameNative opaque/0; Proton/DXVK também diferem.
FPS não medido. Diag7-split preparado/replay PASS, não compilado/GPU não testado,
sem ZIP novo. Próximo: isolar HANG/wait-idle de batch1/mutex,
chaining e breadcrumbs antes de chamar fix de produção. Hang report real não exercitado.
Fechamento na main:45 testes focados PASS, syntax11 shell/4 PowerShell PASS,
evidência nativa/220readbacks revalidada; capturas privadas não publicadas.
[Resultados e limites](../../../data/devices/SM-S926B/2026-10-02-gpu-report-12/RESULTS.md).
[O que o diag6 contornou e como fechar o fix](../investigations/diag6-hang-recovery.md).

### Snapshot anterior — 0022, estabilidade primeiro

**Cuphead0022 TESTED / FAIL; hang não resolvido.** Driver verificado por maps/hash,
fence GFX18:15:03.183, DEVICE_LOST18:15:05.242, GTO214→215/GPF0.
Snapshot depois da perda: ~2,49GB/93BOs populated, processo vivo/sleeping.
Memória alta/RAM swap não provam OOM/GPU swap como causa. Nenhum probe concorrente.
GTA0022 NOT TESTED. Produção
0001–0022: formatos de vertex prolog/GPL por desc_gfx_level, não gfx_level.
O A/B reproduz frame preto no0021, Samsung PASS, fix parcial dynamic PASS/GPL
FAIL, ambos corrigidos PASS. Seis casos/1+512 draws, zero erros/guardas.
220/220=0019, AHB14/14/imports/triângulos/memória preservados, GTO214/GPF0.
Replay22/104 e rebuild idêntico. ABI/P6 não rerodados nesta rodada.
14 compute PASS; raw capturado depois de reconectar ADB, counters estáveis.

Diag5-prolog separado registra prolog no ring e reset durante STALL; corrige
idade lida antes do lock. Sem avail/UF0/timeout maior. Build/replay22+2/112 PASS,
**CPU/device/GPU/game NOT TESTED**: ADB desconectou antes do envio. Não validar
addon pela regressão do0022 puro. Fonte/build externos retornaram à produção22;
instrumentação salva separadamente. Reconectar ADB para controles antes de
enviar o ZIP diagnóstico. Nenhuma configuração/cache do jogo alterada.
**Entrega posterior:** ADB reconectado, ZIP0022 completo no Download do telefone,
hash conferido. Diag5 permanece não enviado/testado; teste gameplay é do0022 puro.
Alterações sem commit/push; junction mantém os caminhos alinhados.
[Evidência atual](../../../data/devices/SM-S926B/2026-10-02-vertex-prolog-11/RESULTS.md).

### Snapshot 0021 — depois do teste Cuphead 0020

**Cuphead 0020 TESTED / FAIL**: corrupção antes do hang, fence GFX sem sinal
às 16:36:42.145, DEVICE_LOST às 16:36:44.354, GTO 212→213/GPF=0.
ICD real conferido por maps/hash. Sem recorder no 0020, job culpado OPEN.
Não recuperar vs. diag3/4 avail não é comparação de uma variável; não culpar
VOPD por isso. Memória alta não prova leak/OOM; cache BCn=1 não prova cache hit.

**Produção 0001–0021**, ZIP `AMD_RADV_Quasar_v0.2.1.zip` no PC/celular,
hash conferido. ACO respeita agora `no_delay_alu`; dump 3→0 ocorrências de
`s_delay_alu`. 14 compute PASS, ABI 9/3/0, P6 35/2/0, 220/220 = 0019.
Novo probe de layout: 534 readbacks PASS em Samsung/0020/0021, direto e
Wrapper/BCn; 120 checks AHB PASS. Sem reprodução do bug visual nesses casos.
**Cuphead0021 TESTED / FAIL**, corrupção não resolvida pelo relato. PID16215,
hash correto; fences GFX presas às 17:14:28, DEVICE_LOST às 17:14:30.717.
Header→loss67,902 s (~41 s antes do 0020 neste lançamento), GTO213→214/GPF0.
~2,49 GB/87 BOs populated após loss; não prova OOM nem regressão causal de
tempo (gameplay sem controle cronometrado). GTA0021 NOT TESTED. TF continua FAIL.
Sem addons, avail/UF0 ou mudança de cache/configuração; logger ainda pendente.
Alterações sem commit/push, junction mantém os dois caminhos alinhados.
[Evidência vigente](../../../data/devices/SM-S926B/2026-10-02-visual-delay-10/RESULTS.md).

### Snapshot 0020 — anterior ao teste do Cuphead

**Produção 0001–0020**, ZIP `AMD_RADV_Quasar_v0.2.0.zip` entregue ao PC/celular.
ACO ignorava `has_vopd=false`; fix no scheduler validado nativamente com
sete casos compute em padrão e wave64, wrong=0/guardas=0, sem novos TDRs.
220/220, AHB 14/14, ABI 9/3/0 e P6 35/2/0 preservados.
Transform feedback segue FAIL. Cuphead/GTA e corrupção visual com 0020
**NOT TESTED**, não corrigidos por declaração. Produção não contém os addons
diag3/4, a mudança avail ou UF0; logger underflow continua pendente.
Alterações desta rodada sem commit/push; os dois caminhos são a mesma junction.
[Resultados e hashes](../../../data/devices/SM-S926B/2026-10-02-vopd-fix-09/RESULTS.md).

O restante desta seção é o snapshot **anterior ao 0020**.

Série de produção **0001–0019**. Cuphead com diag3-avail **TESTED / FAIL**: três sessões,
108 incrementos no GTO global, GPF=0; stalls continuam sem FAULT do guard. Pico GPU temporário
~6,15/6,22 GB, depois ~2,60 GB e BOs constantes durante vários TDRs. Menus não comprovam
gameplay estável. Nem fence externo permanentemente perdido, nem leak/GMR, nem contexto
culpado foram demonstrados. Corrupção visual constante permanece OPEN.

**diag4-uf1/uf0**, experimentais: ambos avail + consulta de reset durante STALL; só UF0 omite
user fence GFX no 940. Ambos nativamente 220/220 = 0019, triângulo 3/3, AHB 14/14,
imports/image-memory e compute→GFX PASS, GTO 108→108. ZIPs com hashes conferidos em Download
do PC e celular. **Cuphead UF0 TESTED / FAIL**, PID23037: GTO +25 (108→133, 134 no arquivo
posterior), RESET=1 sem GUILTY nas consultas; BOs ~2,6 GB/populated durante stalls.
Omitir user fence não é fix suficiente. UF1/Samsung equivalente e GTA diag4 NOT TESTED.
Não atribuir o timeout a outro contexto nem à memória apenas por esses registros.
[Resultados atuais](../../../data/devices/SM-S926B/2026-10-02-cuphead-memsync-08/RESULTS.md) ·
[memória/sync](../investigations/memory-sync-investigation.md) · [JimVulkan](../../../docs/references/jimvulkan-xclipse-comparison.md) ·
[530/920, mapa SOURCE sem prova de hardware](../../../docs/references/xclipse-530-920-portability-map.md).

As seções seguintes são checkpoints históricos, não o índice vigente.

## 0019 (2026-10-01): descriptor pool corrigido; diag2 enviado

Série atual **0001–0019**, replay 19/102 PASS. Esgotamento devolvia
FRAGMENTED_POOL; a camada BCn instalada usava set nulo e crashava no probe.
0019 corrige retorno, cleanup e tamanho da arena; fragmentação real preservada.
Wrapper + BCn explícito: 40 readbacks corretos em 4 rodadas/256 MiB extras.
220/220 versus 0018, 210/220 Samsung, AHB/imports/triângulos preservados.

Cuphead **diag1 TESTED / FAIL**: primeiro erro ETIME de sync.materialize
~5,08 s, depois device loss. Corrupção constante pelo relato, não apenas
efeito do hang. Pressão de memória observada, leak e causa física OPEN.
Crash CPU BCn reproduzido é distinto do timeout GPU do jogo.
0019/diag2 gameplay, artefato e execução GPU do addon **NOT TESTED** ao fechar.
ZIP diag2 enviado ao Download do S926B; ID **Quasar-v0.1.9-diag2**, manter
baseline Ludashi auto/BCn=3 e runtime, trocar só ICD e capturar com ADB.
[Evidência vigente, hashes e pendências](../../../data/devices/SM-S926B/2026-10-01-cuphead-pool-06/RESULTS.md).
As seções seguintes são snapshots históricos, não o índice vigente.

## Histórico Ludashi: Cuphead DX11/x64 e GTA DX9/x86 — device loss nos dois

Quasar 0018 identificado por hash: dois jogos iniciam, mas ambos têm
`VK_ERROR_DEVICE_LOST`; três screenshots mostram corrupção. Stock sem loss
nas janelas e sem artefatos pelo relato. Não é PASS global/estável.
Proton 11 ARM64EC, DXVK 2.3/2.3.1 GPLAsync, auto/BCn=3: não são o runtime
e o modo do último GameNative. PE confirma x64 e x86; problema não parece
exclusivo de 32 bits/app. Recursos/imagens/layout/descriptors/lifetime/sync
são hipóteses; separar artefato visual de causa do loss. Sem novo fix de ICD.
Logs completos de todos os buffers, dois apps/exit-info e identidades salvos
antes de liberar ADB; íntegros privados/ignorados. Diag1 jogos NOT TESTED.
Próximo: trocar só ICD no Ludashi, manter auto/BCn=3/runtime; coletar com
`quasar/scripts/collect-gta-diag.ps1 -Package com.ludashi.benchmark`.
[Relatório e imagens](../../../data/devices/SM-S926B/2026-10-01-winlator-games-05/RESULTS.md).

## diag1: opaque/off FAIL; instrumentação para a primeira falha

Último controle GTA SA / 0018 confirma `opaque` e descriptorBuffer=0:
**TESTED / FAIL**, device loss 12,082 s após reset. Causa primária OPEN.
Não repetir esses controles como pendentes. Build diagnóstica separada
**Quasar-v0.1.8-diag1**, logger ligado por padrão, ring 256 e dump na primeira
falha; retorno/errno/duração, handles, IBs e origem da perda de queue/device
em stderr/logcat. Não é fix; timeouts/features e produção 0001–0018 intactos.
Compilação/ZIP/replay 18+1/105, seis testes parser e sintaxe coletor PASS.
ADB voltou: logger CPU no S926B e coletor PASS; execução do ICD/GTA diagnóstico
**NOT TESTED**, sem tratar falhas sintéticas do selftest como faults de GPU.
Próximo: selecionar o pacote novo, manter opaque/off, coletar sem fechar jogo
com `quasar/scripts/collect-gta-diag.ps1`. Logs integrais privados ignorados.
[Relatório vigente](../../../data/devices/SM-S926B/2026-10-01-gta-diag1-04/RESULTS.md).
As seções seguintes são snapshots anteriores.

## 0018: import FD 32-bit PROVEN; GTA SA continua TESTED / FAIL

**Série vigente 0001–0018**, Mesa 26.3-devel `e1f3f372`, sem root.
Descriptor heap OPAQUE_FD importado agora fica na janela GPU 32-bit correta
e executa em três offsets; matriz 13 PASS/1 SKIP. Replay 18/100 PASS.
0017 × 0018 220/220, stock × 0018 210/220, ABI 9/3/0, P6 35/2/0,
AHB 14/14 e triângulo 10/10 preservados; P7.2 continua OPEN.
ZIP novo `AMD_RADV_Quasar_v0.1.8.zip` em Downloads, 0.1.7 preservado.
O usuário testou 0018 no GTA: **device loss com descriptorBuffer=1 e com
=0 confirmado no log**. Off sozinho não resolve. O auto → opaque proposto
aqui também falhou depois, conforme diag1 acima; causalidade do fix nativo ao
hang não demonstrada. `Documents/xclipse` forneceu referência SGPU estática,
não um fault do kernel instalado nem autorização para supor recovery.
[Evidência vigente](../../../data/devices/SM-S926B/2026-10-01-gta-import-va32-03/RESULTS.md).

## Histórico GTA SA / 0017 no S926B: TESTED / FAIL

Agora com Proton 10 ARM64EC-2 e DXVK 2.7.1 GPLAsync, o jogo inicia e mostra
imagem 3D com 0017/r2 em auto, mas congela: frames caem a zero, áudio e
processo continuam. DXVK info confirma `VK_ERROR_DEVICE_LOST` em dois
lançamentos. Samsung agora capturado: frames continuam após reset D3D9,
sem device loss na janela. `BadImplementation`/Present existe nos dois,
não demonstra a causa. Descriptor buffers: Quasar=1/Samsung=0; próximo A/B
desliga só essa feature, ainda NOT TESTED. Causa OPEN; driver/ZIP inalterados.
Não é PASS de gameplay/FPS.
[Relatório A/B](../../../data/devices/SM-S926B/2026-10-01-gta-sa-dxvk-info-02/RESULTS.md).

## P7.1e confirmado: fix de memória, TestD3D x86 e fonte original

**Ganho atribuído ao fix p71e incorporado no 0017:** TestD3D x86/DX9 passou
de 1,6 para 55–60 fps em `auto`, com p71e original no **S721B**,
GameNative/Bionic, Proton 10 ARM64EC e DXVK 2.7.1. O PR #4 publicou a fonte
original como referência; a série ativa não muda. O resultado confirma o
mecanismo nesse cenário, não FPS de GTA SA ou do ZIP 0017 no S926B.
[Relato](../../../data/devices/SM-S721B/2026-09-29-level2-gamenative/RESULTS.md) ·
[comparação das fontes e diagnóstico GTA SA](../../../quasar/docs/p71e-source-review-20261001.md).

## P71f / 0017: política de memória p71e integrada

**Baseline da rodada P71f: 0001–0017.** Foreign DMA_BUF e AHB host-visible recusados,
opaque preservado; RMILAYOUT=1 do 0016 mantido. API e casos GPU PROVEN no
S926B: opaque placed/CPU↔GPU, dma-buf nativo roundtrip, AHB 14/14, triângulo
10/10; Nível 1 220/220 contra 0016 e 210/220 contra stock, ABI 9/3/0,
P6 35/2/0. Replay pristine dos 17 patches: 98 arquivos iguais ao build.
ZIP stripped validado por HAL; pacote em Downloads, sem instalação nos apps.
**FPS estável/compatibilidade geral do 0017 no S926B: NOT PROVEN**;
fonte original agora disponível, sem identidade de implementação/binário.
GTA SA inicialmente parou antes do Vulkan (`wine` não encontrado, status 255),
superado com Proton na tentativa posterior; agora há falha gráfica acima. O ZIP
v0.1.7 contém o SO 0017 correto; identidade do driver instalado ainda não
confirmada por hash. P7.2 mantém os mesmos limites.
[Fix e A/B](../../../data/devices/SM-S926B/2026-10-01-p71f-memory-fix-01/RESULTS.md).

**Pacote em Downloads atualizado:** `AMD_RADV_Quasar_v0.1.7.zip`, nome
interno `Quasar-v0.1.7-0017-r2`, versão de pacote 2. Mesmo SO 0017, sem
novo build; ZIP anterior em backup. ID r2 selecionado e identidade Quasar
confirmados no log DXVK; hash do SO privado no app não lido.
[Metadados e hashes](../../../packages/quasar940-adrenotools/README.md).

## Atualização P7.2: auditoria 64-bit, compatibilidade OPEN

No SM-S926B, sem mudar o ICD 0016: TF/counter/query falham; compute image/texel/
null falha no padrão e passa exigindo wave64. Buffers robust/null e recursos
dinâmicos/array não uniforme/dispatch indireto passam nos casos especificados.
Os demais anúncios continuam não provados. DXVK nativo não é o mesmo caminho
que DXVK pelo Wrapper GameNative; Winlator e workloads DX9/10/11 no S926B
ainda precisam de validação. 32-bit/WoW64 adiado por pedido do usuário.

Regressão: **Quasar 0016 × stock 210/220; anterior × 0016 220/220;
stock × stock 220/220**. Triângulo 10/10 em cada driver, ABI 9/3/0, P6 35/2/0.
[Matriz](../../../quasar/docs/dxvk-compatibility.md) ·
[brutos](../../../data/devices/SM-S926B/2026-10-01-p72-dxvk-audit-01/RESULTS.md).

## Resultado vigente (2026-10-01): gráficos funcionando — Nível 1 e Nível 2

**PROVEN no SM-S721B e no SM-S926B** (mesmo SoC Exynos 2400 / `s5e9945`). Série
de patches 0001–0016 nos dois aparelhos, mais 0017 validado no S926B;
no S926B o ICD foi compilado só a partir do repositório e
reproduziu triângulo, Nível 1 e compute
([confirmação](../../../data/devices/SM-S926B/2026-10-01-p71b-confirm-01/RESULTS.md)).
Nível 2 medido no S721B:

| Frente | Resultado | Evidência |
| --- | --- | --- |
| Triângulo | determinístico; a variabilidade de P6.2–P6.9 era o bloco Samsung `CVC_*` não inicializado | [P6.9c](../../../data/devices/SM-S721B/2026-09-27-p69c-01/RESULTS.md) |
| Cor | idêntica ao stock com `gl_FragCoord`, varyings e constantes (export 4×f32) | [P6.9f](../../../data/devices/SM-S721B/2026-09-27-p69f-01/RESULTS.md) |
| Nível 1 | 210/220 resultados de 57 cenas idênticos byte a byte ao driver Samsung; os 10 restantes não são bugs | [P7.0](../../../data/devices/SM-S721B/2026-09-28-p70-level1/RESULTS.md) |
| Nível 2 | DX9, DX10, DX11, DX12, Vulkan e OpenGL (Zink) na tela no GameNative, 60 fps | [P7.1](../../../data/devices/SM-S721B/2026-09-29-level2-gamenative/RESULTS.md) |
| Memória x86 / auto | TestD3D DX9 55–60 fps com p71e original no S721B; fix portado no 0017 | [P7.1e e revisão](../../../quasar/docs/p71e-source-review-20261001.md) |
| Compute | ABI `9/3/0`, P6 `35/2/0` (= P5.2 no S926B) | idem |

Aberto: TF e compute-image padrão (P7.2); regenerar o patch 0014; Nível 2 no
SM-S926B. Fix de política de memória integrado no 0017 e mecanismo confirmado
com p71e no S721B; GTA SA com 0017 no S926B foi testado e congela,
apesar de imagem inicial. Lista completa em
[`../quasar/docs/graphics-evidence.md`](../../../quasar/docs/graphics-evidence.md) §6.

## Resultado anterior (2026-09-22): controle stock e captura PM4/shaders

O primeiro triângulo Quasar **ainda falha**. O avanço desta etapa é tornar a
comparação objetiva: o mesmo harness via driver Samsung stock passa com
`fs_invocations=1152`, 1152 pixels vermelhos, 2944 pretos,
`wrong_pixels=0` e guardas intactas. Um hook Android por `LD_PRELOAD` capturou
os cinco IBs e os BOs de shader stock sem root.

O shader stock faz primitive export direto sem LDS; o ACO/Quasar gera o
caminho NGG genérico com LDS e outra ABI de user SGPRs. Mesmo igualando no
build experimental `VGT_SHADER_STAGES_EN`, `VGT_GS_ONCHIP_CNTL`,
`VGT_GS_INSTANCE_CNT` e o swizzle físico de cor `0x0105c000`, seis repetições
Quasar ficaram em `clip_primitives=1 fs_invocations=0`, zero pixels. Uma
execução isolada chegou a `fs_invocations=312`, também sem pixels, mas não se
repetiu e é `NOT PROVEN`.

Nenhuma tentativa especulativa foi promovida ao patch Mesa. O repositório
recebe só o harness stock/BPMD, o capturador DRM, o decoder PM4 e a evidência.
O P5.2 de compute permanece `PROVEN` e não foi modificado.

- [Relatório completo P6.2](../../../data/devices/SM-S926B/2026-09-22-p62-graphics-capture-01/RESULTS.md)
- [Tabela de evidência gráfica](../../../quasar/docs/graphics-evidence.md)

## Resultado anterior (2026-09-20): constantes varridas e CFG achatado

**PROVADO NO S926B — e uma correção de avaliação.** A conclusão anterior de
que "CFG bloqueia a maior parte de código real" estava pessimista demais, e só
apareceu porque foi medido em vez de presumido: o NIR do RADV **achata
`if`/`else` em `bcsel` e desenrola laços de contagem constante** antes do
Quasar ver o shader.

| Forma no GLSL | O que o NIR entrega | Quasar |
| --- | --- | --- |
| `if`/`else` produzindo valor | `ult` + `bcsel`, um bloco | **PROVEN** (11 instr, 5 VGPRs) |
| `if` aninhado | dois `bcsel`, um bloco | **PROVEN** (15 instr, 6 VGPRs) |
| `for` trip count constante | desenrolado | **PROVEN** (10 instr) |
| `if`/`else` com store em cada ramo | múltiplos blocos | UNSUPPORTED |
| `for` trip count variável | múltiplos blocos | UNSUPPORTED |

O que exige CFG de verdade é **efeito colateral condicional** e **laço de
contagem variável** — não `if` em geral.

**Constantes varridas.** O domínio era `{1}` mais `{2}` sobre load no byte 0,
com as duas restrições acopladas por acidente. Varredura ACO neste aparelho
(k = 0..100) mostrou `1..64` no campo inline `0x80+k` — exatamente o word que o
encoder já emitia — e `≥65` na forma de duas palavras. 16 constantes
executadas, todas batendo com ACO; `0` é dobrado como identidade.

**Um bug que o `if` aninhado revelou:** `v_cmp` escreve VCC, que é único, e o
NIR agendava os dois compares antes de qualquer uso. Corrigido emitindo o
compare preguiçosamente, no ponto do consumidor. Falhava fechado antes da
correção, nunca com resultado errado.

Matriz: **`p6_device_matrix pass=35 unsupported=2 fail=0`** (era 16).
Regressão P5 intacta: `pass=9 unsupported=3 fail=0`.

- [Relatório](../../../data/devices/SM-S926B/2026-09-20-p52-constants-cfg/RESULTS.md)
- **[Matriz consolidada de compute](../../../quasar/docs/compute-matrix.md)**

## Resultado anterior (2026-09-20, P5.2): 10 VGPRs e matriz consolidada

**PROVADO NO S926B:** um kernel com oito valores independentes vivos ao mesmo
tempo executou corretamente — 22 instruções XIR, 20 valores virtuais,
**`num_vgprs=10`** derivado pelo allocator, `exec_size=156`, 64/64 corretos,
saída idêntica à do ACO no mesmo ICD.

O detalhe que fecha o laço: **`RSRC1` mudou para `0x002c0002`.** Em todos os
kernels anteriores o campo `VGPRS` era 0; aqui é 2, porque `(10−1)/4 = 2`. O
número de registradores que o allocator escolheu chegou ao registrador de
lançamento e o hardware executou com ele.

Subir o budget de instruções de 12 para 40 expôs um bug latente que o budget
pequeno escondia: `finish()` escreve metadata em words fixas 80..83, e um
programa que alcançasse a word 80 seria sobrescrito **silenciosamente**. O
guard que existia checava contra o BO de 64 KiB e não protegia nada disso;
agora recusa com motivo nomeado.

Matriz: `p6_device_matrix pass=16 unsupported=0 fail=0`, regressão P5
`pass=9 unsupported=3 fail=0`.

- [Relatório P5.2](../../../data/devices/SM-S926B/2026-09-20-p52-pressure/RESULTS.md)
- **[Matriz consolidada de compute](../../../quasar/docs/compute-matrix.md)**

**O compute não está fechado.** Deixou de ser o bloqueador para shaders
escalares lineares e **continua** sendo o bloqueador para qualquer shader com
controle de fluxo: o XIR não tem branch nem phi, e o allocator calcula live
range sobre índice linear. CFG é o próximo trabalho e é grande. LDS, barriers,
atomics, images, samplers, 64-bit, vectors e conversões seguem `NOT TESTED`.

## Resultado anterior (2026-09-20): P5 fechado

**PROVADO NO S926B:** a ALU principal executa pelo caminho completo
NIR → XIR → allocator → encoder → GPU: add, sub, and, or, xor, not, shifts,
umin/umax, compare unsigned, b2i32 e select/VCC. Cada forma de instrução foi
medida neste aparelho e comparada com ACO no mesmo SPIR-V/ICD.

O allocator foi exercitado com 3–4 VGPRs, múltiplos valores vivos, dois loads,
quatro ALUs e três recursos. Bindings esparsos `{0,2}` preservam o slot 2.
`TGID.x` foi medido em `s3`; um grid de 8 workgroups executou com
`RSRC2=0x00000086` e escreveu `1..8` sem erro ou violação de guarda.

- Matriz atual: `p6_device_matrix pass=15 unsupported=0 fail=0`.
- Regressão P5: `abi_device_matrix pass=9 unsupported=3 fail=0`.
- [Fechamento, classificação e evidências](../../../data/devices/SM-S926B/2026-09-20-p5-final-01/RESULTS.md)
- [Tabela de aceitação/rejeição do NIR](../../../quasar/docs/nir-acceptance.md)

**Limites vigentes do backend:** mul variável/VOP3, UBO, CFG, TGID.y/z,
LDS/barriers, atomics, images/samplers, wave32 e spill. Eles falham fechado;
nos casos de LDS/atomics/images isso não é alegação sobre a capacidade física
do Xclipse 940, que continua não testada por Quasar.

O próximo marco é Graphics/P6, começando pelo primeiro triângulo, sem continuar
expandindo compute indefinidamente.

## Resultado anterior (2026-09-20, P6): o allocator saiu do host

**PROVADO NO S926B:** o backend deixou de ser um pipeline de forma fixa. O
frontend NIR e o encoder passaram a emitir instrução a instrução, e o
allocator de registradores entregue no P5 — que era correto mas inalcançável,
porque nenhum estágio conseguia produzir mais que um punhado de valores —
passou a ser usado por kernels reais:

| Kernel | XIR | VGPRs | Recursos | Resultado |
| --- | --- | ---: | ---: | --- |
| `C[i] = A[i] + B[i] + 1` | 8 instr, 2 loads, 2 adds | 3 | 3 | 64/64 correto |
| `C[i] = 2A[i] + 2B[i] + 1` | 10 instr, 2 loads, 4 adds | 4 | 3 | 64/64 correto |

Nos dois casos o ACO compilou o mesmo SPIR-V no mesmo ICD e produziu saída
idêntica palavra por palavra — ACO como **controle**, nunca como substituto.
`num_vgprs` 3 e 4 são derivados da alocação; `v_add_nc_u32` com dois VGPRs
distintos e o slot 2 de descriptor (`s[8:11]`) executaram pela primeira vez.

A matriz P5 completa continua `pass=9 unsupported=3 fail=0`, com `exec_size` e
`RSRC3` idênticos — os programas provados seguem byte a byte iguais apesar da
reescrita do encoder.

- [Relatório P6](../../../data/devices/SM-S926B/2026-09-20-p6-01/RESULTS.md)
- [Tabela de aceitação/rejeição do NIR](../../../quasar/docs/nir-acceptance.md)

**Próximo gargalo:** encoding de ALU medido neste aparelho, um opcode por vez.
A estrutura deixou de ser o limite; o que falta para `isub`/`and`/`or`/`xor`/
compare/select são os campos de operando lidos do próprio SM-S926B.

## Resultado anterior (2026-09-20, P5)

**PROVADO NO S926B, no ICD reconstruído em worktree limpo sobre o snapshot
oficial Mesa `26.3.0-devel` `e1f3f372`:** a base RADV foi atualizada (a tag
26.3.0 ainda não existe no upstream; o delta Xclipse+Quasar está materializado
em [um patch reproduzível](../../../quasar/radv-integration/mesa-26.3-devel/README.md))
e o pipeline completo passou de novo no aparelho:

- Matriz classificada **`pass=9 unsupported=3 fail=0`** — blocos
  1/32/64/128/256/512/1024 em X e **`8×8×1` PASS**: o Xclipse 940 entrega os
  IDs locais X/Y empacotados em `v0` (`RSRC2=0x00000806`,
  `TIDIG_COMP_CNT=1`), com extração por opcodes lidos do binário ACO
  executado nesta peça; `config=derived num_vgprs=2`, 64/64 corretos, zero
  violações de guarda. As três recusas restantes são wave-size deliberadas.
- **Alocador de registradores** (Tarefas 5–6): alocação virtual→VGPR com
  lifetimes, reuso, reservas explícitas e `spill=UNSUPPORTED`; o papel fixo
  `v1=address` foi removido
  (`xirp_ra_unit=PASS positives=8 negatives=2 address_fixed_v1=0`).
- **Cache** sem contaminação nas duas direções, protocolo de cinco passos com
  cache persistente no aparelho.
- **Controle ACO** passando no mesmo ICD. Delta ACO 26.2.1→26.3.0 registrado:
  o `RSRC1` do ACO perdeu o bit 30 (`MEM_ORDERED`), medido no aparelho
  (`rsrc1=0x002c0001`, 64/64 corretos); nenhum impacto no caminho Quasar.

- [Relatório completo, logs e hashes](../../../data/devices/SM-S926B/2026-09-20-radv263-clean-icd-01/RESULTS.md)
- [Port Mesa 26.3-devel](../../../quasar/radv-integration/mesa-26.3-devel/README.md)
- [Contrato ABI RADV ↔ Quasar](../../../quasar/docs/radv-quasar-abi.md)

## Resultado anterior (2026-09-20, base Mesa 26.2.1)

**PROVADO NO S926B:** a configuração de lançamento deixou de ser fixa. O

`ac_shader_config` é derivado do programa emitido, do layout do pipeline e de
constantes de perfil nomeadas, e a prova é que shaders diferentes produzem
configurações diferentes e executam:

| Bloco | `num_vgprs` | `exec_size` | `RSRC3` | Resultado |
| --- | ---: | ---: | --- | --- |
| `1×1×1` | 1 | 64 | `0x80000020` | 1/1 correto |
| `64×1×1` | 2 | 72 | `0x80000030` | 64/64 correto |

Workgroups `1, 32, 64, 128, 256, 512, 1024 × 1 × 1` executaram com
`wrong=0 guard_violations=0`. `8×8×1` e wave32 falham fechado. O cache voltou
a ficar ativo em modo install, com a identidade do backend na chave; uma
entrada ACO não satisfaz uma busca Quasar e vice-versa, medido com o binário
devolvido identificado no log.

- [Relatório ABI/config genéricos](../../../data/devices/SM-S926B/2026-09-20-radv-quasar-abi-01/RESULTS.md)
- [Manifesto e hash do ICD](../../../data/devices/SM-S926B/2026-09-20-radv-quasar-abi-01/manifest.json)
- [Contrato ABI RADV ↔ Quasar](../../../quasar/docs/radv-quasar-abi.md)

## Resultado anterior (2026-09-19)

**PROVADO NO S926B:** uma aplicação Vulkan real criou e submeteu o shader
`B[id] = A[id] + 1` pelo caminho:

```text
Vulkan → RADV → NIR explicit-IO → Quasar → binary/config RADV
       → COMPUTE_PGM_* → Xclipse 940
```

O teste usa dois SSBOs, 64 lanes e guardas. O log prova
`program_installed=1`, `compiler=quasar`, `aco_compiled=0`, criação do pipeline,
`vkQueueSubmit`, `vkQueueWaitIdle`, 64/64 valores corretos e zero violações de
guarda. O programa instalado tem digest `0x712c88d204ca0b4a`; a primeira palavra
no upload RADV é a primeira palavra emitida pelo Quasar. Duas execuções
independentes passaram.

O caminho é opt-in por `RADV_QUASAR_INSTALL=1`. Um shader fora do subconjunto
foi recusado com `-ENOTSUP`, `program_installed=0`, `aco_compiled=0` e sem
fallback silencioso. Sem a opção, o mesmo ICD preservou e passou pelo ACO
normal.

- [Relatório Vulkan/RADV/Quasar no S926B](../../../data/devices/SM-S926B/2026-09-19-radv-quasar-install-01/RESULTS.md)
- [Manifesto e hash do ICD](../../../data/devices/SM-S926B/2026-09-19-radv-quasar-install-01/manifest.json)
- [Build anterior do hook shadow](../../../data/devices/SM-S926B/2026-09-19-radv-shadow-build-01/RESULTS.md)
- [Ponte direta NIR/programa](../../../data/devices/SM-S926B/2026-09-19-radv-shadow-bridge-gpu-01/RESULTS.md)

## Fechamento da ABI mínima

O overlay cria um `radv_shader_binary_legacy`, preserva o layout esperado pelo
RADV e instala código Quasar de 65.536 bytes com execução até `s_endpgm`. O
`exec_size` agora é reportado pelo encoder e conferido contra o terminador
antes do upload.

O gate deixou de ser uma comparação literal com o primeiro kernel. O layout de
user SGPR, descriptors e workgroup vem do passe de argumentos do RADV; o que o
programa exige vem do encoder; `sgpu_compute_config_derive()` produz
`RSRC1/2/3` a partir dos dois mais as constantes de perfil do Xclipse 940, ou
nomeia o motivo da recusa. O RADV e o Quasar derivam independentemente quais
valores de lançamento o shader consome e precisam concordar exatamente nas
duas direções. Cada bit das três palavras está documentado em
[radv-quasar-abi.md](../../../quasar/docs/radv-quasar-abi.md).

O RADV existente continua responsável por BO, VA, upload, residency, command
buffer, queue submit e espera. Não há um segundo winsys Quasar dentro do RADV.
O cache de shader deixou de ser ignorado: a identidade do backend (modo
install, versão de ABI, versão de codegen, digest do perfil) entra no hash do
pipeline, e as duas direções da contaminação ACO↔Quasar foram medidas no
aparelho.

## Regressões e limites

- Os testes host atuais passaram: XIR 26/16, ISA 32/13, multi 25/55, config
  79/26, allocator 8/2 e formatos 3/3. `test_config` reproduz as palavras
  lançadas e cobre o enable TGID.x; spill continua UNSUPPORTED.
- Os cinco clientes SGPU atuais foram recompilados com NDK r29 e passaram no
  aparelho, incluindo fail-closed, equivalência de IB, rebind e guardas.
  Uma falha intermitente de `address` (`multi_close status=-5`) foi observada
  uma vez e não reproduzida em cinco execuções seguintes; está registrada em
  [2026-09-20-radv-quasar-abi-01](../../../data/devices/SM-S926B/2026-09-20-radv-quasar-abi-01/RESULTS.md).
- O caminho ACO normal passou no mesmo ICD, inclusive para um shader que o
  Quasar recusa.
- A suíte histórica ampla ainda não está verde: 196 testes, 73 falhas e 28
  erros, principalmente por capturas binárias não versionadas e hashes CRLF
  antigos em um checkout LF. Isso é dívida de auditoria, não foi ocultado nem
  contado como aprovação.
- `dmesg` não é legível por este usuário. `logcat` não mostrou fault, reset ou
  hang de GPU nos testes, mas a visibilidade de kernel é limitada.
- O eixo local cobre X de 1 a 1024 lanes e `8×8×1` com X/Y empacotados.
  `TGID.x` e um grid de 8 workgroups também passaram. Local Z e TGID.y/z
  continuam recusados; exigem entregas que ainda não foram medidas na peça.
- wave32 continua fora. Blocos de até 32 invocações exigem
  `VK_EXT_subgroup_size_control` com `requiredSubgroupSize=64`, senão o RADV
  escolhe wave32 e a instalação falha fechado.
- A ALU principal e três recursos estão provados; descriptor slot 2 e o buraco
  `{0,2}` executam. UBO, dynamic descriptor offsets, arrays de descriptors,
  LDS, scratch, barriers, atomics, controle de fluxo, imagens, graphics, WSI e
  apresentação não são suportados pelo backend atual.

## Progresso por frente

As porcentagens abaixo são **estimativas de marco de engenharia**, não
conformidade Vulkan ou CTS.

| Frente | Progresso |
| --- | ---: |
| GPU/UAPI | 100% |
| Memória/VM | 100% |
| Submission/fence | 100% |
| Execução GPU | 100% |
| Relocations | 90% |
| API do backend | 85% |
| Pipeline | 80% |
| Emitter/XIR | 70% |
| SPIR-V/NIR | 55% |
| Compilador Xclipse | 45% |
| Compilador genérico | 10% |
| Integração RADV | 70% |
| Vulkan Compute | 60% |
| Graphics | 0% |
| WSI | 0% |
| Driver completo | 10% |

## Próximo critério de saída

O P5 está fechado no subconjunto documentado. O próximo critério é P6: um
primeiro triângulo real, preservando as matrizes compute como regressão.

Os limites de compute não desapareceram: CFG, UBO, LDS/barriers, atomics e
images/samplers terão de voltar ao roadmap antes de conformidade ampla. Eles
deixam de bloquear o início de Graphics porque estão isolados, fail-closed e
documentados, não porque tenham sido declarados completos.
