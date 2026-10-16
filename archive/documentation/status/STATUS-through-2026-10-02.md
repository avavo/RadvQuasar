# Quasar — Project Status

> Documento histórico preservado na reorganização de 2026-10-03.
> Para o estado vigente, consultar [estado atual](../../../docs/current-status.md).

> 2026-10-02: **Cuphead0022 TESTED / FAIL, hang não resolvido**, GTO214→215/GPF0.
> Produção22 preservada. **Diag6-hang** separado agora captura GPU breadcrumbs,
> mainIB/SPIR-V/NIR/programaACO/prolog/registradores. Serializa submits e aborta
> no hang: diagnóstico, não fix; pode alterar timing/FPS. Snapshot não-hang,
> logger, vertex, dependência finita/220readbacks/AHB/memória PASS, GTO215 estável.
> Replay22+3/112 e39 testes host PASS. **Diag6 TESTED**: Cuphead passou do ponto
> de hang e GTA SA rodou no Ludashi pelo relato; capturas161,210s/83,129s de STAT
> sem FAULT/STALL, GTO215/GPF0. GTA GameNative progrediu220,400s de STAT; rodada concluída.
> Não é estabilidade prolongada nem fix de produção: HANG também batch1/mutex,
> elimina chaining entre command buffers e mantém shader info. Usuário: visual
> só no Ludashi, GTA/GameNative sem artefato; resourceauto/cache1 versus opaque/0.
> FPS não medido. Diag7-split host replay PASS, compile/GPU/game NOT TESTED; sem ZIP novo.
> Relatório de hang real continua NOT TESTED nesta variante.
> ZIP0.2.2_diag6 completo no Download do telefone, hash conferido; configs intactas.
> Fonte/build produção22 restaurados, SO idêntico; junction alinhada; fechamento na main.
> Fechamento:45 testes focados/syntax11 shell+4 PowerShell/evidência220 PASS.
> [Evidência vigente](../../../data/devices/SM-S926B/2026-10-02-gpu-report-12/RESULTS.md).
>
> As entradas seguintes são snapshots históricos.

> 2026-10-02 (0022 / S926B): **hang dos jogos ainda NOT PROVEN corrigido**.
> Prioridade do usuário: estabilidade antes do visual. Duas tabelas de vertex
> prolog corrigidas para desc_gfx_level; GPL/dynamic antes frame preto agora PASS.
> 220/220 preservados, AHB14/14/imports/memória PASS, GTO214/GPF0 estáveis.
> Replay22/104 e rebuild idêntico. **Cuphead0022 TESTED / FAIL**, SO real confirmado:
> fence GFX18:15:03.183, DEVICE_LOST18:15:05.242, GTO214→215/GPF0.
> 73,995s desde header não mede tempo de gameplay. GTA0022 NOT TESTED.
> Diag5-prolog separado (clock/reset/prolog), sem avail/UF0/timeout maior:
> build/replay22+2/112 PASS; device/GPU/game NOT TESTED, ADB desconectado.
> Fonte/build externos de volta à produção22; rawcompute14 casos capturados/PASS.
> ADB reconectado; ZIP0022 completo no Download do celular, hash conferido.
> Diag5 gameplay pendente; produção0022 não resolveu o hang do Cuphead.
> Junction mantém os docs alinhados; sem commit/push novo.
> [Evidência atual](../../../data/devices/SM-S926B/2026-10-02-vertex-prolog-11/RESULTS.md).
>
> As entradas seguintes são snapshots históricos.

> 2026-10-02 (0021 / S926B): **Cuphead 0020 TESTED / FAIL**.
> Corrupção visual antes do hang; fence GFX presa às 16:36:42, DEVICE_LOST
> às 16:36:44, GTO 212→213, GPF=0. Causa física ainda OPEN.
> **Produção 0001–0021**: ACO agora respeita também `no_delay_alu`.
> Emissão removida no dump; 14 compute PASS, ABI 9/3/0, P6 35/2/0,
> graphics 220/220 preservados. 534 readbacks de layout e 120 checks AHB
> passam em Samsung/0020/0021; não reproduzem a corrupção do jogo.
> ZIP 0.2.1 no Download do PC/celular, hashes conferidos; **Cuphead0021 FAIL**:
> fences GFX presas, DEVICE_LOST 67,902 s após header, GTO213→214/GPF0.
> Travou ~41 s antes do 0020 neste lançamento; gameplay não cronometrado.
> Visual não resolvido pelo relato. GTA0021 NOT TESTED. Sem addons/cache edits.
> Documentos/código alinhados pela junction, alterações ainda sem commit/push.
> [Evidência atual](../../../data/devices/SM-S926B/2026-10-02-visual-delay-10/RESULTS.md).
>
> As entradas seguintes são snapshots históricos.

> 2026-10-01 (0019 + diag2 / S926B): **descriptor pool fix PROVEN**.
> 0018 retornava fragmentação no esgotamento; camada BCn instalada crashava
> atualizando set nulo. 0019 corrige retorno/cleanup/arena; BC1/BC3 + RGBA8,
> 4 rodadas, 256 MiB extras, 40 readbacks wrong=0/guards=0.
> 220/220 versus 0018, 210/220 stock, AHB 14/14, imports e triângulos PASS.
> Cuphead diag1 **TESTED / FAIL**, primeiro erro sync.materialize ETIME ~5,08 s.
> Pressão de memória observada; leak e causa do hang OPEN. Artefato é constante.
> **Não confundir timeout do jogo com crash CPU do probe.** 0019/diag2 jogos
> NOT TESTED; ZIP diag2 completo enviado ao Download do aparelho para teste.
> Série atual 0001–0019, addon diag2 separado, replay 19/102 e 19+1/107 PASS.
> [Evidência vigente](../../../data/devices/SM-S926B/2026-10-01-cuphead-pool-06/RESULTS.md).
>
> As entradas abaixo preservam o estado das rodadas anteriores.

> 2026-10-01 (Winlator Ludashi / S926B): Cuphead DX11/x64 e GTA DX9/x86
> iniciam/renderizam com 0018, mas **DEVICE_LOST confirmado nos dois** e
> screenshots mostram corrupção. Stock sem loss nas janelas, sem artefatos
> pelo relato; não é "100% aprovado". Bitness/ICD conferidos. Proton 11,
> DXVK 2.3/2.3.1 GPLAsync, auto/BCn=3; não idênticos ao GameNative anterior.
> Todos os buffers e logs relevantes salvos antes de desconectar ADB;
> dados integrais privados, só imagens/resumo/whitelist publicados.
> Diag1 nos jogos NOT TESTED; próximo teste troca só ICD no Ludashi.
> Hipótese comum de recursos/imagens/endereços/lifetime/sync, causa OPEN.
> [Evidência vigente](../../../data/devices/SM-S926B/2026-10-01-winlator-games-05/RESULTS.md).
>

> 2026-10-01 (diag1 / SM-S926B): **GTA também FAIL com opaque/off**,
> device loss 12,082 s após reset. Causa OPEN. Build diagnóstica separada
> **Quasar-v0.1.8-diag1**: 256 eventos, primeira falha + retorno/errno/duração,
> sync/IBs/arquivo-linha em stderr/logcat; logger ligado por padrão.
> Compilação/ZIP/replay 18+1/105, parser 6/6 e sintaxe coletor PASS;
> ADB voltou: logger CPU no S926B e coletor PASS; execução ICD/GTA diagnóstico
> **NOT TESTED**. Falhas do selftest são sintéticas, não faults da GPU.
> Produção 0001–0018 e ZIPs anteriores preservados, sem novo fix de gameplay.
> Próximo: capturar com o addon mantendo opaque/off; coletor não fecha jogo.
> [Evidência vigente](../../../data/devices/SM-S926B/2026-10-01-gta-diag1-04/RESULTS.md).
>
> As entradas seguintes são snapshots das rodadas anteriores.

> 2026-10-01 (0018 / SM-S926B): **import FD na janela GPU 32-bit PROVEN**.
> Descriptor heap importado executa em três offsets, wrong=0/guards=0.
> Série atual 0001–0018; replay 18 patches/100 arquivos. Matriz descriptor
> 13 PASS/1 SKIP, 220/220 contra 0017, 210/220 stock; ABI/P6/AHB preservados.
> **GTA SA continua TESTED / FAIL**, com descriptorBuffer=1 e =0 efetivo.
> Off sozinho não resolve. O controle auto × opaque proposto aqui foi
> coletado depois e também falhou; ver entrada diag1 acima.
> ZIP 0.1.8-0018 em Downloads, 0.1.7 preservado; sem fix de gameplay atribuído.
> [Evidência atual](../../../data/devices/SM-S926B/2026-10-01-gta-import-va32-03/RESULTS.md).
>
> As entradas seguintes são snapshots das rodadas anteriores.

> 2026-10-01 (GTA SA / SM-S926B): **TESTED / FAIL neste cenário.** Quasar
> 0017/r2, Proton 10 ARM64EC-2, DXVK 2.7.1 GPLAsync, auto: imagem 3D inicial,
> depois frames zeram, áudio/processo vivos; aviso do filtro 0017 presente.
> DXVK info confirma `VK_ERROR_DEVICE_LOST` em dois lançamentos Quasar.
> Samsung capturado continua após reset D3D9, sem device loss na janela;
> BadImplementation/Present existe nos dois. Descriptor buffers: Quasar=1,
> Samsung=0; A/B com a feature desligada ainda NOT TESTED. Causa OPEN, sem fix;
> não declarar 60 fps funcional pelo overlay.
> [Diagnóstico A/B](../../../data/devices/SM-S926B/2026-10-01-gta-sa-dxvk-info-02/RESULTS.md).

> 2026-10-01 (PR #4, P7.1e / SM-S721B): **fix de memória confirmado em
> TestD3D x86/DX9: 1,6 → 55–60 fps com auto.** Ganho atribuído à política
> p71e incorporada no 0017. Medição com p71e original, GameNative/Bionic,
> Proton 10 ARM64EC, DXVK 2.7.1; não é teste de FPS do 0017 no S926B.
> Fonte original publicada como referência; série ativa 0001–0017 inalterada.
> GTA SA no S926B parou antes do Vulkan: Wine 9.2 não encontrado, status 255.
> [Revisão da fonte, evidência e limites](../../../quasar/docs/p71e-source-review-20261001.md).

> 2026-10-01 (P71f / 0017): **fix p71e integrado, RMILAYOUT=1 preservado.**
> Política de FD/AHB/opaque, overrides e GPU transfers PROVEN no S926B.
> Série 0001–0017 reaplicada sobre a base: 98 arquivos iguais ao build.
> Regressão: 220/220 contra 0016, 210/220 contra stock; triângulo 10/10,
> AHB 14/14, ABI 9/3/0, P6 35/2/0. ZIP stripped validado via HAL.
> Pacote `Downloads/quasar940-p71f-0017.zip`, sem instalação em apps/sistema.
> FPS/jogos 32-bit com 0017 e auto real do Wrapper no S926B **NOT TESTED**;
> o p71e original no S721B foi confirmado acima. P7.2 segue OPEN.
> [Resultados](../../../data/devices/SM-S926B/2026-10-01-p71f-memory-fix-01/RESULTS.md).

> 2026-10-01 (P7.2, SM-S926B): **auditoria 64-bit executada; compatibilidade
> OPEN, sem mudança no ICD 0016.** TF/counter/query falham; quatro casos de
> compute image/texel/null falham no padrão e passam exigindo wave64. Buffers
> robust/null e UBO/SSBO dynamic + array não uniforme + dispatch indireto passam.
> Anúncios inventariados não são suporte provado. DXVK upstream e Wrapper
> GameNative são caminhos diferentes. Regressão preservada: **0016 × stock
> 210/220; ICD anterior × 0016 220/220; stock × stock 220/220**; triângulo
> 10/10 em cada driver, ABI 9/3/0, P6 35/2/0. 32 bits/WoW64 adiados.
> [Matriz](../../../quasar/docs/dxvk-compatibility.md) ·
> [evidência](../../../data/devices/SM-S926B/2026-10-01-p72-dxvk-audit-01/RESULTS.md).

> 2026-10-01 (SM-S926B): **PROVEN — driver reproduzido só a partir do
> repositório e confirmado no S926B.** Mesa `e1f3f372` + série compilados nesta
> máquina (832/832, 0 warnings). Triângulo 40/40; com `CVCINIT=0`, 2/20 e as
> falhas de setembro deste aparelho (`fs=206/186/704/544`) voltam. Nível 1
> 210/220 com as mesmas 10 diferenças do S721B; compute ABI 9/3/0, P6 35/2/0.
> **Patch 0016:** `CB_RMI_GL2_CACHE_CONTROL` no layout do 940 por padrão; o
> valor capturado passa de `0x00880004` (regressão do 0007) a `0x00800040`,
> igual ao stock, sem mudança no Nível 1, no triângulo nem no compute.
> [Resultados](../../../data/devices/SM-S926B/2026-10-01-p71b-confirm-01/RESULTS.md).

> 2026-10-01 (revisão de documentação): a série de patches 0001–0015 foi
> reaplicada do zero sobre um Mesa `e1f3f372` limpo: tudo aplica, mas o
> **0014 precisa de `git apply --recount`** (cabeçalho de hunk errado; o
> binário não é afetado). Índice da série, ordem exata e pendências em
> [`quasar/radv-integration/mesa-26.3-devel/README.md`](../../../quasar/radv-integration/mesa-26.3-devel/README.md).

> 2026-09-30 (P7.1b, SM-S721B): **PROVEN.** `textureCompressionBC` era
> anunciado sem BC4–BC7 amostráveis (o 940 só decodifica BC1–BC3 e
> `emulate_bc` nunca era atribuído); o NieR:Automata mostrava blocos de lixo.
> Agora segue `emulate_bc` (desligado; o Wrapper emula BCn como com o stock).
> p71a vs p71b 220/220, stock vs p71b 210/220, ABI 9/3/0, P6 35/2/0,
> `vk_ahb_probe` 30/30. **Aberto:** jogos x86 de 32 bits a 1,6 fps com memória
> "auto" do Wrapper; 60 fps com "opaque" (contorno). Patch 0015.

> 2026-09-29 (P7.1, SM-S721B): **Nível 2 PROVEN — imagem na tela.** O heap
> GTT (único do 940) passa a `DEVICE_LOCAL`; sem isso a WSI do Wrapper
> abortava. No GameNative, AIO-Graphics-Test 64 bits: DX9, DX10, DX11, DX12
> (vkd3d), Vulkan e OpenGL (Zink) a 60 fps. Nível 1 sem regressão. Patch 0014.
> [Resultados](../../../data/devices/SM-S721B/2026-09-29-level2-gamenative/RESULTS.md).

> 2026-09-28 (P7.0, SM-S721B): **Nível 1 PROVEN — 210/220 resultados
> gráficos idênticos ao driver Samsung** (eram 69/220), sem variável de
> ambiente. Bateria nova `quasar/tools/vk-scenes.c` (57 cenas). Nove bugs
> corrigidos: runs DB no mapa MGFX, alfa forçado pelo bit 20 de P6.5, NGG
> culling, export FP16 4×f32 com bit 23, bancos de VGPR, FMASK/DCC em MSAA,
> `CB_COLOR_ATTRIB` Samsung, alpha-to-coverage, depth bias D16. Os 10
> restantes não são bugs do driver. Compute ABI 9/3/0, P6 35/2/0. Patch 0013.
> [Resultados](../../../data/devices/SM-S721B/2026-09-28-p70-level1/RESULTS.md).

> 2026-09-27 (P6.9e/f, SM-S721B): **PROVEN.** (1) O preâmbulo gráfico (1201
> dwords) era escrito num buffer de 512 desde P6.3 — overflow de heap que
> causava `free(0x2a9)` e SPIR-V corrompido (patch 0011). (2) O 940 só lê o
> primeiro VGPR de um export 16-bit empacotado: exportar como `32_ABGR` deixa
> `const4`, gradiente, varying e triângulo **idênticos ao stock** (patch 0012).
> **Corrige P6.5:** os bits 20+21 forçavam B=0/A=1, coincidência do vermelho.
> [Resultados](../../../data/devices/SM-S721B/2026-09-27-p69f-01/RESULTS.md).

> 2026-09-27 (P6.9d, SM-S721B): CVC ligado por padrão (patch 0010), 50/50
> sem variável; `=0` reproduz as falhas antigas. Sem sombreamento 2×2. Achado
> o bloqueio seguinte: cor não constante saía com R=B=0.
> [Resultados](../../../data/devices/SM-S721B/2026-09-27-p69d-01/RESULTS.md).

> 2026-09-27 (P6.9c, SM-S721B): **causa da variabilidade P6.2–P6.9
> encontrada.** Os dwords de contexto `0xdd..0xe3` são o bloco exclusivo
> Samsung `CVC_*` (binning com `ALLOW_SKIP_BIN`), não `PA_SC_CLIPRECT_*_EXT`;
> o stock os zera, o Quasar herdava o estado do cliente anterior. Zerados no
> ctx init: **143/143** triângulos corretos contra 50/67. `fs=312`/`1024` eram
> cobertura completa. Auditoria de layout de registradores contra o header do
> 940: a mudança de posição de bits do P6.9 parte 2 está errada (knob
> `RMILAYOUT`, ainda desligado). Patches 0008/0009.
> [Resultados](../../../data/devices/SM-S721B/2026-09-27-p69c-01/RESULTS.md) ·
> [auditoria](../../../quasar/docs/register-layout-audit-20260927.md).

> 2026-09-24 (P6.9 parte 2) — *corrigido por P6.9c: os blocos eram bins
> pulados pelo `CVC_*`; a mudança de posição de bits abaixo está errada, a de
> valor está certa.* **OPEN / ANALYZED, ainda não PASS.** Corrige
> P6.7: com `QUASAR_BIG_TRIANGLE=1` (sem ápice estreito), a mesma perda de
> fragmentos aparece como bloco retangular alinhado a 16/32px, nunca como
> corte suave — não é efeito de geometria. Capturas independentes com o
> mesmo `fs_invocations` dão a mesma imagem byte a byte (4/4 em `fs=704`).
> Dois bugs reais corrigidos em `ac_cmdbuf.c` (`CB_RMI_GL2_CACHE_CONTROL`:
> valor numérico e posição de bits de cache-policy diferem entre GFX10 e
> GFX11 no silício real; `info->gfx_level` mascarado usado em vez de
> `info->desc_gfx_level`, mesma classe do fix do P6.6) e um diagnóstico
> novo (`RADV_XCLIPSE_PS_PARTIAL_FLUSH`, dreno de shader-engine que o
> código já pede mas nunca materializa no IB). **Os três testados 10× por
> geometria: REJECTED** para a variabilidade — mesma distribuição já
> conhecida, sem hang, sem regressão. Fixes mantidos (corretos,
> independentes); diagnóstico desligado por padrão. Próximo passo:
> `RADV_XCLIPSE_CBGL2=1`, knob já existente nunca testado.
> [Relatório P6.9 parte 2](../../../data/devices/SM-S926B/2026-09-24-p69-cachepolicy-02/RESULTS.md) ·
> [evidência gráfica](../../../quasar/docs/graphics-evidence.md).

> 2026-09-24 (P6.9 parte 1): **OPEN / ANALYZED, ainda não PASS.** Eixo D da
> matriz de vida útil (contexto Vulkan/kernel novo dentro do mesmo
> processo, o item que P6.8 deixou sem testar) rodado com ferramenta nova
> `vk-triangle-context-matrix.c`: cada iteração cria e destrói um `VkDevice`
> inteiro no mesmo processo/`VkInstance`, confirmado por código
> (`radv_device.c:1599`) que isso emite um `ioctl`
> `AMDGPU_CTX_OP_ALLOC_CTX` real, contexto de kernel genuinamente novo.
> Stock 10/10 `fs=1152` (valida a ferramenta); Quasar, dois lotes de 10,
> `186,186,206,206,206,206,206,206,206,206` e `186×10` — **0/20 PASS**,
> mesma assinatura já conhecida. **Contexto residual no processo:
> REJECTED** como explicação isolada. Os dois BOs pós-submit que P6.8
> encontrou variando sem identificar foram identificados (tamanho/VA/timing
> cruzados com o código-fonte): são `image_mem` e `readback_mem` — o
> próprio resultado do render, não metadata oculto; as outras 13 BOs
> pré-submit seguem byte-idênticas. Nenhum código do ICD mudou. Restam sem
> prova: primitive export real, comandos implícitos do kernel, estado
> interno de binning/tile/cache, e regressão P5.2 no ICD gráfico.
> [Relatório P6.9](../../../data/devices/SM-S926B/2026-09-24-p69-context-bo-01/RESULTS.md) ·
> [evidência gráfica](../../../quasar/docs/graphics-evidence.md).

> 2026-09-23 (P6.8): **OPEN / ANALYZED, ainda não PASS.** Samsung stock:
> 10/10 fresh, 10/10 mesmo CB e 10/10 CB novo; Quasar fresh variável
> (`206,312,186,186,186,186,186,206,206,186`, 1/10 imagem correta).
> Mesmo CB Quasar reenviado 10× no mesmo processo/contexto deu
> `206,206,186,206,186,206,206,186,206,186` com os IBs diretos 24/672
> dwords byte-idênticos. Capturados também os chunks CS e o preâmbulo
> indireto de 1232 dwords; 13 BOs pré-submit idênticos em 10 runs, só
> saídas pós-submit variaram. Principais PA_SC/viewport/scissor físicos
> coincidem com stock. A/B 10× para `EMIT_MEM_SYNC`, guard-band stock e
> `RELEASE_MEM`+`ACQUIRE_MEM` stock: nenhum fix. Um valor isolado de
> `VGT_SHADER_STAGES_EN` stock travou; não foi promovido. Metadata interna,
> contexto novo no mesmo processo e primitive export real seguem sem
> prova. BPMD pós-draw funcionou e foi sanitizado, mas não expôs a
> fronteira de rasterização; dump bruto não foi publicado por conter
> BO/task data. **Correção de P6.7:** draw IB idêntico não torna impossível uma
> solução por estado/sequência. Nenhum código do ICD mudou.
> [Relatório P6.8](../../../data/devices/SM-S926B/2026-09-23-p68-raster-01/RESULTS.md) ·
> [evidência gráfica](../../../quasar/docs/graphics-evidence.md).

> 2026-09-23 (P6.7): **variabilidade do rasterizador investigada a fundo,
> causa não isolada — não é PASS.** Achado central: capturado o command
> buffer real de duas execuções do mesmo comando com resultados diferentes
> (`fs_invocations=206` vs `186`) — os 672 dwords são **byte a byte
> idênticos**. Isso exclui apenas diferenças dentro desses 672 dwords
> como explicação do par, não o preâmbulo indireto ou estado/metadata.
> `QUASAR_ROW_MAP` mostra corte consistente perto do ápice do triângulo, não
> ruído aleatório. Três hipóteses testadas e descartadas: corrida entre bins
> (impossível — imagem inteira cabe num único bin de 128×128), desabilitar
> binning (**travou o processo de teste**, recuperável, prova que binning
> não é opcional neste chip), forçar sincronização real pós-draw (sem
> efeito). Atribuição da causa ao rasterizador de função fixa e a afirmação
> de que correção por comando é impossível eram hipóteses, não provas.
> Classificado
> ANALYZED, não PROVEN (mesmo padrão do P6.4). `vkCmdCopyImageToBuffer`/
> color export (P6.5/P6.6) intactos, compute P5.2 intacto (11/11), stock
> intacto.
> [Detalhe completo](../../../status/PORT_STATUS.md) · [evidência](../../../quasar/docs/graphics-evidence.md) ·
> [patch](../../../quasar/radv-integration/mesa-26.3-devel/p67-rasterizer-variability-20260923).

> 2026-09-23 (P6.6): **`vkCmdCopyImageToBuffer` está provado byte a byte
> correto**, fechando um defeito bem mais antigo ("ler uma imagem por
> descritor retorna zeros") documentado desde o início da investigação
> gráfica. Reativado um log `[TEX_DESC]` que existia mas nunca executava
> (código morto), revelou que o campo `FORMAT` do descritor de textura usava
> `gfx_level` mascarado (código `56`, GFX10.3) em vez de `desc_gfx_level`
> (código `42`, GFX11 real) — campo que já existia no código com o
> comentário "Use for descriptor (V#/T#) encoding" e já era usado
> corretamente para buffers, nunca para imagens. Endereço/largura/altura/tipo
> no descritor já estavam corretos; só o formato usava a tabela errada,
> fazendo a unidade de textura real (GFX11) não reconhecer e retornar zero.
> Corrigido em `ac_build_gfx10_texture_descriptor()`. Confirmado com
> `copy_mismatch=0 de 4096` em 5/5 execuções (buffer de readback comparado
> diretamente contra a imagem real, não só contra o ideal), incluindo num
> binário reconstruído do zero só dos patches versionados. Ainda não é PASS
> do triângulo: `wrong_pixels=0` determinístico depende de uma causa
> diferente e já conhecida (cobertura incompleta do rasterizador,
> `fs_invocations` variando). P6.6 BLOCKER RESOLVED / FOLLOW-UP REQUIRED.
> Compute P5.2 intacto (5/5), stock intacto.
> [Detalhe completo](../../../status/PORT_STATUS.md) · [evidência](../../../quasar/docs/graphics-evidence.md) ·
> [patch](../../../quasar/radv-integration/mesa-26.3-devel/p66-descgfxlevel-fix-20260923).

> 2026-09-23 (P6.5): **a cor do triângulo Quasar está provada byte a byte
> idêntica ao stock.** A conclusão do P6.4 ("`SPI_SHADER_COL_FORMAT` ausente
> da IB") estava errada — o par `(Z_FORMAT=0, COL_FORMAT=4)` sempre esteve
> presente no endereço físico remapeado certo; o decodificador só não
> aplicava o remap Titan/MGFX2 ao resolver nomes. A causa real: **cinco bits
> reservados no dword de controle da instrução EXP de cor** (12, 17, 20, 21,
> 23) que o stock seta e o ACO nunca setava. Isolados um a um no aparelho:
> **bits 20+21 juntos reproduzem os valores de pixel do stock byte a byte**
> (`ff0000ff`×1152 dentro, `000000ff`×2944 fora), determinístico 5/5.
> Promovido a default. Correção ao P6.3: o teste do bit 19 nunca rodou de
> verdade (`gfx_level>=GFX11` nunca é true neste chip). Ainda não é PASS:
> `framebuffer_readback` (cópia via descritor) continua zerado — bate com um
> achado **já documentado antes deste trabalho** (leitura de imagem por
> descritor retorna zero), mecanismo diferente, não investigado agora.
> Compute P5.2 intacto (10/10), stock intacto.
> [Detalhe completo](../../../status/PORT_STATUS.md) · [evidência](../../../quasar/docs/graphics-evidence.md) ·
> [patch](../../../quasar/radv-integration/mesa-26.3-devel/p65-colorexp-fix-20260923).

> 2026-09-23 (P6.4): sem regressão do P6.3 (`fs_invocations=206`
> determinístico, 5/5). Bloqueio de cor isolado muito mais estreito:
> `image_dump` mostra 752 pixels tocados, bounding box exatamente a forma
> do triângulo, **um único valor uniforme `ff00ff00`** em todos — não é
> corrupção, é cor uniformemente errada. O PS decodificado está
> **matematicamente correto** (par FP16 R,G em v0 / B,A em v1, convenção
> AMD padrão); o valor errado é `v0` duplicado — o hardware nunca lê `v1`.
> Causa aparente: `SPI_SHADER_COL_FORMAT` computado certo (`FP16_ABGR`,
> confirmado por log) mas **ausente da IB real** capturada (confirmado por
> três métodos independentes). Cinco hipóteses testadas e descartadas/
> revertidas (RB+, formato GFX11 do CB_COLOR_INFO, cache `tracked_regs`
> confirmado vazio, dois formatos de bypass incondicional — um travou o
> processo de teste, recuperável). Causa exata não fechada nesta sessão.
> [Detalhe completo](../../../status/PORT_STATUS.md) · [evidência](../../../quasar/docs/graphics-evidence.md).

> 2026-09-22 (P6.3, avanço causal): **o rasterizador produz fragmentos pela
> primeira vez em toda a investigação P6/P6.2/P6.3**, de forma determinística.
> Causa raiz do bloqueio original (`fs_invocations=0`): o kernel open-source
> deste aparelho pula CLEAR_STATE inteiro para a família MGFX (530 **e** 940),
> deixando centenas de registradores de contexto sem default. Gerada uma
> tabela de 624 registradores a partir do próprio `clearstate_gfx10.h` do
> kernel e ligada por padrão para o 940 (mecanismo já existia, só nunca fora
> ativado nem preenchido para este chip). A/B limpo no S926B: knob desligado
> = `fs_invocations=0` (5/5); ligado = `fs_invocations=206` (5/5),
> determinístico nas duas direções. Ainda não é PASS — o bloqueio moveu para
> escrita/formato de cor (`wrong_pixels=4096`, canal alfa incompleto).
> Compute P5.2 intacto. [Detalhe completo](../../../status/PORT_STATUS.md) ·
> [evidência](../../../quasar/docs/graphics-evidence.md).

> 2026-09-22 (P6.3, antes do avanço de clear-state): EXP do VS/NGG decodificado byte a byte contra stock —
> **primitive export idêntico**, única diferença é o bit 19 (não documentado
> pela AMD) no export POS0, presente no stock e ausente em todo o ACO. Duas
> hipóteses implementadas e testadas no S926B com evidência limpa e
> **descartadas**: bit 19 (knob opt-in, sem efeito em três execuções) e
> `VGT_GS_MAX_VERT_OUT` para NGG-VS (nunca emitido pelo RADV; testado, sem
> efeito). Recuperado sem commit de uma sessão anterior: ~15 mudanças de
> registrador e ~30 binários de teste no aparelho. Testados em dois lotes:
> `fs_invocations=312` é **reprodutível mas não determinístico** (24/30 num
> lote, 2/28 no lote seguinte, mesma sequência) — **race condition real**,
> não causada por nenhuma das ~30 configurações testadas. Refina o "NOT
> PROVEN" do P6.2 em vez de resolvê-lo. Compute P5.2 intacto.
> [Detalhe completo](../../../status/PORT_STATUS.md) · [evidência](../../../quasar/docs/graphics-evidence.md).

> 2026-09-22 (P6.2): o primeiro triângulo Quasar ainda não passa, mas agora há
> controle stock e captura real sem root. O mesmo harness pelo driver Samsung
> produz `fs_invocations=1152`, 1152 pixels vermelhos, 2944 pretos,
> `wrong_pixels=0` e guardas intactas. Um interposer DRM por `LD_PRELOAD`
> capturou cinco IBs stock e os BOs dos shaders; o stock usa primitive export
> direto sem LDS, enquanto o ACO/Quasar usa NGG genérico com LDS e outra ABI
> de user SGPRs. O build experimental igualou quatro palavras físicas
> relevantes ao stock, incluindo `VGT_SHADER_STAGES_EN`,
> `VGT_GS_ONCHIP_CNTL` e `CB_COLOR0_ATTRIB3=0x0105c000`, mas seis repetições
> ainda deram `clip_primitives=1 fs_invocations=0` e zero pixels. Uma rodada
> isolada deu `fs_invocations=312`, também sem pixels, e não se reproduziu:
> **NOT PROVEN**. Nenhum delta especulativo do Mesa foi promovido; só as
> ferramentas de captura/decodificação, o controle stock no harness e a
> documentação foram versionados. Compute P5.2 permanece intacto.
> [Relatório completo](../../../data/devices/SM-S926B/2026-09-22-p62-graphics-capture-01/RESULTS.md).

> 2026-09-21/22 (P6 graphics): o triângulo ainda não renderiza, mas o defeito
> foi isolado a uma fatia bem mais estreita. `VK_QUERY_PIPELINE_STATISTIC_
> CLIPPING_PRIMITIVES_BIT` no S926B mede `clip_invocations=1 clip_primitives=1
> fs_invocations=0`: o clipper/NGG produz uma primitiva válida, e o
> **rasterizador de função fixa não gera nenhuma amostra** para ela. Um leitura
> de imagem por descritor zerada (ACO puro, sem código Quasar) foi medida e
> descartada como causa separada, não o bloqueio do triângulo. Confirmado
> sistêmico (não peça defeituosa) num segundo SM-S721B com o mesmo `icd.so`
> via coleta Termux/root. Um incidente de reprodutibilidade foi corrigido no
> caminho: 284 linhas do overlay (gate `RADV_XCLIPSE_MGFX2`, viewport
> intercalado, `CB_COLOR0_*` registrador-a-registrador, workarounds de
> `SPI_PS_INPUT_*`) existiam só num cache local e nunca tinham sido commitadas;
> recuperadas e reintegradas. O projeto ganhou nomenclatura própria para os
> chips Xclipse — **Magellan** (940, antes "Mariner"), **Titan** (530),
> **Voyager** (920) — com `deviceName` do Vulkan corrigido para mostrar o nome
> certo, puramente textual. Sem regressão de compute. Esse era o limite
> daquela sessão; o interposer DRM de P6.2 depois capturou IBs e shaders sem
> root. [Detalhe completo](../../../status/PORT_STATUS.md) ·
> [evidência](../../../quasar/docs/graphics-evidence.md) ·
> [nomenclatura Xclipse](../../../quasar/docs/xclipse-naming.md).

> 2026-09-20: constantes do add varridas e controle de fluxo achatado aceito.
> **Correção de avaliação:** dizer que "CFG bloqueia a maior parte de código
> real" estava pessimista demais — o NIR do RADV achata `if`/`else` em `bcsel`
> e desenrola laços de contagem constante antes do Quasar, então essas formas
> chegam como um bloco e passam. PROVADO NO S926B: `if`/`else` (5 VGPRs), `if`
> aninhado com dois `bcsel` (6 VGPRs), laço desenrolado, e 16 constantes de add
> (`1..64` inline `0x80+k`, `≥65` em duas palavras, `0` dobrado) — todas
> batendo com ACO. Um bug apareceu no caso aninhado: `v_cmp` escreve VCC, que é
> único, e o NIR agendava os dois compares antes dos usos; corrigido emitindo o
> compare preguiçosamente no consumidor. Falhava fechado, nunca errado.
> Matriz `pass=35 unsupported=2 fail=0`. Resta store condicional (encoding a
> medir) e laço variável (live range sobre grafo).
> [Resultado](../../../data/devices/SM-S926B/2026-09-20-p52-constants-cfg/RESULTS.md) ·
> [matriz](../../../quasar/docs/compute-matrix.md).

> 2026-09-20 (P5.2): oito valores vivos ao mesmo tempo no S926B —
> `num_vgprs=10` derivado, 22 instruções XIR, `exec_size=156`, 64/64 corretos
> e saída idêntica à do ACO. **`RSRC1` passou a `0x002c0002`**: o campo `VGPRS`
> saiu de 0 para 2, provando que o número escolhido pelo allocator chega ao
> registrador de lançamento. Subir o budget de instruções expôs um bug latente
> (metadata em words fixas 80..83 sobrescreveria código maior, em silêncio);
> agora há guard com motivo nomeado. Matriz `pass=16 unsupported=0 fail=0`.
> Matriz consolidada de compute em
> [quasar/docs/compute-matrix.md](../../../quasar/docs/compute-matrix.md).
> O compute **não** está fechado: CFG segue UNSUPPORTED e é o próximo trabalho.
> [Resultado](../../../data/devices/SM-S926B/2026-09-20-p52-pressure/RESULTS.md).

> 2026-09-20 (P5 fechado): compute básico foi consolidado no SM-S926B e o
> próximo marco passa a ser o primeiro triângulo. A matriz Quasar/ACO tem
> `pass=15 unsupported=0 fail=0`; a regressão P5 continua
> `pass=9 unsupported=3 fail=0`. Além da ALU VOP2, `not`, compare unsigned,
> b2i32 e select/VCC executam. `TGID.x` foi medido em `s3` e um grid de 8
> workgroups produziu `1..8` com `RSRC2=0x00000086`, `wrong=0` e guards
> intactos. UBO, CFG, TGID.y/z, LDS/barriers, atomics, images e samplers estão
> explicitamente classificados como limites do backend, não como suporte de
> hardware negado. [Fechamento e matriz](../../../data/devices/SM-S926B/2026-09-20-p5-final-01/RESULTS.md).

> 2026-09-20 (P6b): nove operações inteiras de ALU executam no S926B — `sub`,
> `and`, `or`, `xor`, `min`, `max`, `shl`, `lshr`, `ashr` — cada uma com
> controle ACO do mesmo SPIR-V no mesmo ICD e saída idêntica. Os opcodes foram
> lidos de binários ACO compilados **neste aparelho**, não inferidos de outra
> peça; os shifts são as formas reversas, e `v_lshrrev_b32 = 0x19` bate com o
> opcode que a extração de IDs empacotados já usava. `a - b` chega ao NIR como
> `iadd(a, ineg(b))` e é fundido no mesmo `v_sub_nc_u32` que o ACO emite.
> Matriz `p6_device_matrix pass=11 unsupported=0 fail=0`, sem regressão.
> [Resultado](../../../data/devices/SM-S926B/2026-09-20-p6-02-alu/RESULTS.md).

> 2026-09-20 (P6): o alocador de registradores saiu do host. Frontend NIR e
> encoder passaram a emitir instrução a instrução — antes ambos eram pipelines
> de forma fixa, e por isso o allocator do P5, embora correto, nunca recebia
> mais que um punhado de valores. No S926B: `C[i]=A[i]+B[i]+1` com 3 VGPRs e
> 3 recursos, e `C[i]=2A[i]+2B[i]+1` com 4 VGPRs e 4 adds, ambos 64/64
> corretos, `aco_compiled=0`, e saída idêntica à do ACO compilando o mesmo
> SPIR-V no mesmo ICD (ACO como controle). Primeira execução de
> `v_add_nc_u32` com dois VGPRs distintos e do slot 2 de descriptor. Matriz P5
> intacta: `pass=9 unsupported=3 fail=0`, com `exec_size`/`RSRC3` idênticos.
> [Resultado](../../../data/devices/SM-S926B/2026-09-20-p6-01/RESULTS.md) ·
> [aceitação do NIR](../../../quasar/docs/nir-acceptance.md).

> 2026-09-20 (P5): base RADV atualizada para o snapshot oficial Mesa
> `26.3.0-devel` `e1f3f372` (a tag 26.3.0 ainda não existe no upstream), com o
> delta Xclipse+Quasar materializado em um patch reproduzível e o ICD
> reconstruído em worktree limpo e **validado no SM-S926B**: matriz classificada
> `pass=9 unsupported=3 fail=0`, agora com `8×8×1` PASS (IDs locais X/Y
> empacotados em `v0`, `RSRC2=0x00000806`, `num_vgprs=2`), controle ACO no
> mesmo ICD e cache sem contaminação nas duas direções. O emissor ganhou
> alocador de registradores (virtual→VGPR, lifetimes, reuso, spill
> UNSUPPORTED) e o papel fixo `v1=address` foi removido
> (`xirp_ra_unit=PASS 8/2 address_fixed_v1=0`). Delta ACO 26.2.1→26.3.0
> (RSRC1 bit 30 `MEM_ORDERED`) registrado com validação no aparelho.
> [Resultado e reprodução](../../../data/devices/SM-S926B/2026-09-20-radv263-clean-icd-01/RESULTS.md) ·
> [port Mesa 26.3](../../../quasar/radv-integration/mesa-26.3-devel/README.md).

> Snapshot anterior de 2026-09-20 (base Mesa 26.2.1): `ac_shader_config` e o gate ABI deixaram de ser fixos. `RSRC1/2/3`
> são derivados do programa emitido, do layout do RADV e de constantes de
> perfil nomeadas — um shader `1×1×1` produziu `exec_size=64`, `num_vgprs=1` e
> `RSRC3=0x80000020`, diferente do `72`/`2`/`0x80000030` do kernel original, e
> executou. Workgroups de 1 a 1024 invocações em X passaram no SM-S926B com
> `wrong=0 guard_violations=0`; `8×8×1` e wave32 falham fechado com motivo
> nomeado. O cache voltou a ficar ativo, com a identidade do backend na chave e
> as duas direções da contaminação ACO↔Quasar medidas.
> Matriz: `pass=8 unsupported=4 fail=0`.
> [Resultado e reprodução](../../../data/devices/SM-S926B/2026-09-20-radv-quasar-abi-01/RESULTS.md) ·
> [contrato ABI](../../../quasar/docs/radv-quasar-abi.md).

> Snapshot anterior de 2026-09-19: o primeiro compute Vulkan com código Quasar instalado pelo RADV
> passou no SM-S926B. `B[id] = A[id] + 1`, dois SSBOs, 64 lanes:
> `program_installed=1`, `aco_compiled=0`, pipeline/submit/wait em sucesso,
> 64/64 corretos e guardas intactas. O modo é opt-in e fail-closed; o caminho
> ACO padrão continua passando. [Resultado e reprodução](../../../data/devices/SM-S926B/2026-09-19-radv-quasar-install-01/RESULTS.md).

> Snapshot anterior de 2026-09-19: uma fronteira de NIR emprestado, apropriada para um chamador
> RADV, passou no host e chegou ao backend/GPU no SM-S926B. O caminho ainda é
> iniciado pelo cliente Quasar, não por Vulkan. Rebind pós-fence de programa e
> de BO/descriptor/BO-list também estão comprovados. Estado vigente:
> [docs/current-status.md](../../../docs/current-status.md). Relatório consolidado:
> [RADV integration](../../../data/devices/SM-S926B/2026-09-19-radv-integration-01/RESULTS.md).
> Naquele snapshot, o baseline Jim/Mesa 26.2.1 RADV Android tinha compilado
> 839/839, mas ainda era evidência host-only e não havia sido carregado no 940.
> O overlay shadow tinha compilado 843/843, ainda sem execução Vulkan ou
> instalação do programa Quasar. O marco atual acima superou ambos os limites.

> NIR → XIR → sessão SGPU persistente comprovado: SSBO[16] += 1 duas vezes,
> pipeline CPU destruído antes do CS; wrap/guards/controle passaram. 49 submits,
> 88 checks host e 174 auditorias. Próximo: rebind de programa mantendo o BO.
> [Retomada](../../../data/devices/SM-S926B/2026-09-15-nir-persistent-01/RESULTS.md).

> BOs persistentes + SSBO[16] += 1 nativo comprovados, sem escrita CPU entre
> dispatches; seqnos 1/2/3, wrap e controles. 53 submits (inclui 1 referência
> errada intencional), 76 checks host e 170 auditorias.
> [Retomada](../../../data/devices/SM-S926B/2026-09-15-session-01/RESULTS.md).

> 2026-09-15: construtor SPIR-V → NIR → pipeline reutilizável concluído.
> 43 submits (40 comparativos + 3 pipeline legado), 76 checks host, 166 auditorias.
> Próximo: lifetime de BOs persistentes entre dispatches.
> [Retomada](../../../data/devices/SM-S926B/2026-09-15-nir-constructor-01/RESULTS.md).

> 2026-09-15: cliente NIR usa pipeline XIR reutilizável, validado em 40 submits
> comparativos após sobrescrever os dados do chamador. 76 checks host e 162
> auditorias passaram. [Retomada](../../../data/devices/SM-S926B/2026-09-15-pipeline-nir-01/RESULTS.md).

> NIR → XIR com byte offsets/recurso separado → emitter → GPU validado em40
> submits;76 host,159 auditorias. Código em quasar/, legado em archive/.
> [Retomada](../../../data/devices/SM-S926B/2026-09-14-xir-resource-01/RESULTS.md).

> API reutilizável `sgpu_pipeline_create_xir` adicionada: ownership do programa
> e contrato set/binding/bytes validados no host; dispatch XIR prepara SSBO sem
> split de metadata. [Evidência](../../../data/devices/SM-S926B/2026-09-14-quasar-pipeline-xir-01/RESULTS.md).

> Active code moved to `quasar/`. Historical `archive/radv-xclipse940/build-*`, Mesa
> caches and recorded evidence paths are preserved. Former name: RadvXclipse.

> Recurso256KiB e bit17 confirmados:20000 capturado,20004/20008 previstos;
> 40 submits próprios,76 host,155 auditorias. NIR fechado.
> [Retomada](../../../data/devices/SM-S926B/2026-09-14-ab-resource256-01/RESULTS.md).

> B em1fffc previsto sem captura e comprovado:4 submits, fence/readback/wrap/
> guards/control passaram.76 host,150 auditorias. Próximo: recurso256KiB/bit17.
> [Retomada](../../../data/devices/SM-S926B/2026-09-14-ab128-lastword-01/RESULTS.md).

> Recurso128KiB e bit16 de B comprovados:10000 capturado,10004/10008 previstos
> sem captura;36 submits próprios passaram.76 host,147 auditorias; NIR fechado.
> [Retomada](../../../data/devices/SM-S926B/2026-09-14-ab-resource128-01/RESULTS.md).

> A/B model02: fronteiras2000/8000 e relocação da base com literal B fixo
> passaram;40 submits incluindo SSBO0/1/2 e push66.76 host,141 auditorias.
> NIR/opt-in preservados. [Retomada](../../../data/devices/SM-S926B/2026-09-12-ab-model-02/RESULTS.md).

> Modelo A/B por byte offset implementado opt-in no BO64KiB; duas capturas
> novas e36 casos GPU, incluindo sete índices sem captura.138 auditorias.
> Limite ISA de B ainda desconhecido. [Retomada](../../../data/devices/SM-S926B/2026-09-12-ab-review-01/RESULTS.md).

> NIR agora executa os offsets comprovados4/63/64/1023/1024/1025, incluindo
> ambas as formas de addressing. 48 casos GPU,76 checks host,135 auditorias.
> [Estado vigente](../../../data/devices/SM-S926B/2026-09-12-index1025-review-01/RESULTS.md).

> Dez passos: stride normalizado na referência e transição real de forma em
> SSBO1023→1024. Ambas executadas pelo encoder próprio com fence/readback.
> 61 checks host,132 auditorias. [Retomada](../../../data/devices/SM-S926B/2026-09-12-ten-steps-01/RESULTS.md).

> Carry SSBO63/64 capturado e executado pelo encoder/API: e05000fc→e0500100,
> oito casos com fence/readback/guards/control passaram. Sem generalização;
> NIR permanece0/1/2. [Estado vigente](../../../data/devices/SM-S926B/2026-09-09-carry-review-01/RESULTS.md).

> S926B: passes Mesa revalidados e SSBO[2]+1 capturado, integrado e executado
> por NIR/encoder próprio, incluindo índice calculado e regressão push+66.
> 61 checks host,126 auditorias. [Estado vigente](../../../data/devices/SM-S926B/2026-09-08-index2-gpu-01/RESULTS.md).

> Reuso upstream: folding/algebraic Mesa integrados, seis novas formas com
> equivalência byte a byte. 57 checks host e123 auditorias passam.
> ADB sem dispositivo: frontend novo ainda não reexecutado na GPU; offsets
> continuam restritos. [Retomada](../../../data/devices/SM-S926B/2026-09-08-upstream-reuse-host-01/RESULTS.md).

> Três passos concluídos: referência input[1], encoder próprio e NIR no S926B.
> SSBO[1]+1 tem fence/readback/wrap/guards/control comprovados; regressões passam.
> 36 checks host e 120 auditorias. Próximo: provar outro offset/composição.
> [Estado vigente](../../../data/devices/SM-S926B/2026-09-08-three-steps-03/RESULTS.md).

> NIR -> SSBO[0]+1/+2 -> emitter/API -> fence/readback confirmado no S926B,
> incluindo cópias e regressão push. 34 checks host e116 auditorias passam.
> Próximo bloqueio: offsets/recursos além da forma fixa.
> [Estado vigente](../../../data/devices/SM-S926B/2026-09-08-nir-ssbo-gpu-01/RESULTS.md).

> Encoding SSBO próprio +1/+2 executado no S926B: 8 casos, wrap, guards e
> no-dispatch passaram. Push recompilado também passou. 111 auditorias.
> NIR SSBO ainda pendente. [Retomada](../../../data/devices/SM-S926B/2026-09-08-ssbo-encoding-01/RESULTS.md).

> Novo avanço: leitura SSBO +1/+2 capturada e executada pela referência Samsung,
> com wrap. Descoberto delta nativo em0x28 e mudança de estado SH[2e42]/SH[2e13].
> Ainda não integrada ao emitter/NIR próprio. [Evidências](../../../data/devices/SM-S926B/2026-09-08-ssboread-reference-01/RESULTS.md).

> 2026-09-08, avanço: shader com cópias locais passou via NIR na GPU apesar de
> rejeitado pelo parser antigo; comparado a referência direta com igualdade
> IR/programa antes do submit. [Resultados](../../../data/devices/SM-S926B/2026-09-08-nir-copy-gpu-01/RESULTS.md).

> 2026-09-08: SPIR-V -> Mesa spirv_to_nir -> NIR -> lowering Xclipse -> emitter
> -> SGPU CS/fence/readback passou no S926B para +1/+2/+66/+0x12345678, com wrap, guards e
> controles. 23 checks host e 98 auditorias passam. Backend ainda restrito;
> não é compilador ISA genérico. [Resultados](../../../data/devices/SM-S926B/2026-09-08-nir-gpu-01/RESULTS.md).

> Marco vigente: pipeline restrito com programa próprio/reutilizável passou no
> S926B, incluindo binding inválido e controle negativo. 88 auditorias passam.
> [Resultados](../../../data/devices/SM-S926B/2026-09-07-pipeline-01/RESULTS.md).

> Marco vigente: captura Samsung e execução independente do literal
> `0x12345678` passaram em captura, emissor, SPIR-V/API e template offline,
> incluindo wrap e controle negativo. 85 auditorias direcionadas passam.
> [Captura](../../../data/devices/SM-S926B/2026-09-07-literal12345678-01/RESULTS.md),
> [fluxo SPIR-V](../../../data/devices/SM-S926B/2026-09-07-literal12345678-03/RESULTS.md).

> Marco vigente: `sgpu_submit_run()` extraiu o ciclo BO/VA/BO-list/IB/CS/fence/
> readback para backend reutilizável. Probe e cliente de quatro chamadas no
> mesmo processo passaram no S926B; VAs relocadas e SPIR-V compacto também.
> O descritor fornecido pelo chamador também passou com fence/readback.
> [Resultados](../../../data/devices/SM-S926B/2026-09-07-submit-api-01/RESULTS.md) e
> [repetição instrumentada](../../../data/devices/SM-S926B/2026-09-07-descriptor-api-02/RESULTS.md).

> Marco vigente: frontend SPIR-V restrito em C traduz para IR/emissor e executa
> no S926B. Renumeração e rejeições verificadas; 64 auditorias passaram.
> [Resultados](../../../data/devices/SM-S926B/2026-09-07-spirv-01/RESULTS.md).

> Marco vigente: emissor C em src/sgpu_program.c integrado ao probe/build;
> executável gera o kernel e roda sem arquivos de captura. 59 auditorias passaram.
> [Resultados](../../../data/devices/SM-S926B/2026-09-07-emitter-01/RESULTS.md).

> Marco vigente: +66 construído pelo gerador restrito passou no S926B com wrap,
> fence/readback e controle negativo. Próximo: literal de32 bits. 55 auditorias.
> [Resultados](../../../data/devices/SM-S926B/2026-09-07-add66-01/RESULTS.md).

> Marco vigente: constantes64/65 e programa+65 construído de template validados
> por submit próprio. Gerador offline limitado a1/2/64/65; 51 auditorias passaram.
> [Resultados](../../../data/devices/SM-S926B/2026-09-07-constants-01/RESULTS.md).

> Marco vigente: add1/add2 diferem em um byte nativo; efeito confirmado por
> submit próprio em três entradas, incluindo wrap. 45 auditorias passaram.
> [Resultados](../../../data/devices/SM-S926B/2026-09-07-add2-01/RESULTS.md).

> Marco vigente: `value + 1u` executado por submit próprio, três entradas e wrap
> uint32 confirmados por fence/readback. Próximo: captura comparativa `+2u`.
> [Resultados](../../../data/devices/SM-S926B/2026-09-07-add1-01/RESULTS.md).

> Marco vigente: índice32 confirma o terceiro ponto de deslocamento, com fence,
> readback e IB idêntico ao baseline. Próximo: correlacionar `value + 1u`.
> [Resultados](../../../data/devices/SM-S926B/2026-09-07-index32-01/RESULTS.md).

> Marco vigente: variante GLSL índice17 capturada e executada por submit próprio;
> diferença nativa de um byte, fence/readback e IB igual ao índice16.
> [Resultados](../../../data/devices/SM-S926B/2026-09-07-index17-01/RESULTS.md).

> Marco vigente: bloco +0x140 em outro BO, origem zerada, fence/readback em dois
> valores e controle negativo passaram. Uso efetivo de USER_DATA1 ainda aberto.
> [Resultados](../../../data/devices/SM-S926B/2026-09-07-metadata-01/RESULTS.md).

> Última atualização: programa relocado para `0x100240000`; dois submits com
> fence/readback e controle sem dispatch passaram. Metadata ainda não separada;
> próximo bloqueio é seu papel/ABI, depois correlação do código nativo.
> [Resultados](../../../data/devices/SM-S926B/2026-09-07-program-01/RESULTS.md).

> Última atualização: relocação de saída/descritor e descritor próprio passaram
> no S926B; programa/metadata ainda fixos.
> [Resultados](../../../data/devices/SM-S926B/2026-09-07-relocation-01/RESULTS.md).

> Último marco 2026-09-07: shader compute capturado do Samsung executou por ioctl
> próprio, com fence/readback e controle sem dispatch. Compilador independente,
> integração RADV e WSI continuam pendentes.
> [Resultados](../../../data/devices/SM-S926B/2026-09-07-shader-01/RESULTS.md).

> Atualização 2026-09-07: primeira execução CP WRITE_DATA comprovada no SM-S926B:
> CS + fence + readback em quatro submits. Shader/RADV seguem pendentes.
> [Estado atual](../../../status/PORT_STATUS.md) e [evidências](../../../data/devices/SM-S926B/2026-09-07-cs-01/RESULTS.md).

The remainder of this file is the original 2026-09-05 status snapshot. It is
historical; use `PORT_STATUS.md` and `docs/30-current-status-2026-09-07.md` for
the current state.

> Atualização local de 2026-09-06: consulte [PORT_STATUS.md](../../../status/PORT_STATUS.md) e
> [a auditoria do erro de importação](../module/LOCAL_FINDINGS.md).
> O texto de 2026-09-05 abaixo é histórico; novos probes de memória/importação
> foram implementados, compilados e executados no SM-S926B. Memória, importação,
> VA de BO importado e sincronização CPU passaram; CS/compute GPU seguem pendentes.

**Status date:** 2026-09-05
**Initial target:** Samsung Xclipse 940 / SM-S721B
**Repository posture:** private, evidence collection and documentation phase

## Executive status

The project is at the **Phase 0 → Phase 1 boundary: Device Tree and platform mapping**. The original Quick Share package and the new results package are hashed, integrity-checked, extracted outside Git, and indexed. The new results package SHA-256 is `59ac6221373572024c0967d642f9ead1f970c6791ff2428cb5c49ae73a5fe7fc`; it contains stage reports, Etapa 4 logs, Etapa 5 compiler analysis, and the vendor ICD. The archives and vendor binaries remain external evidence because license and redistribution status are not yet complete.

The project is not yet at the driver bring-up phase. No statement in this file should be read as proof of a working independent ICD, custom queue submission, compute execution, ISA decoding, compiler lowering, or Mesa integration.

## Evidence ledger

| Area | Current statement | Evidence class | What is still required |
| --- | --- | --- | --- |
| Device | SM-S721B (`r12s`), platform `erd9945`, hardware `s5e9945`. | Confirmed from device logs | Correlate exact build with source revision. |
| Target GPU | Xclipse 940; family `147 (MGFX)`, device `0x73a0`. | Confirmed for capture | Keep later revisions separate. |
| Device Tree | `/sgpu@22200000`, compatible `samsung-sgpu,samsung-sgpu`, common/EVT0 DTSI paths, six register regions, interrupts, power and DMA properties. | Source-backed and partially runtime-correlated | Close clocks, reset, IOMMU, revision and power sequencing. |
| SGPU DRM | `/dev/dri/renderD128` bound to `sgpu`; display is separate on `renderD129`. | Confirmed | Map complete runtime ABI. |
| ASIC/queues | GFX 1 × 10.0 rings `0xf`; COMPUTE 1 × 10.0 rings `0x7`; DMA 0. | Confirmed for capture | Safe ring and queue lifecycle remain open. |
| Memory/VM | 64 KiB GTT BO, CPU touch, VA map/unmap and close worked. | Confirmed for capture | GPU access, residency, cache, and page tables remain open. |
| Firmware | SGPU `2.23.0`, RTL `0x4ea15`; ME/MEC/PFP/RLC metadata observed. | Confirmed for capture | Map exact blobs/load order and licenses. |
| Vendor ICD path | `/vendor/lib64/hw/vulkan.samsung.so` (44,423,944 bytes), mapped in valid SurfaceFlinger snapshot. | Confirmed in production process | Capture detailed Vulkan enumeration from that process. |
| Android loader path | `/system/lib64/libvulkan.so` mapped in SurfaceFlinger; Termux is a different mount namespace. | Confirmed | Document the supported bridge and ABI. |
| Termux Vulkan probe | Only `llvmpipe`, vendor `0x10005`, visible. | Confirmed for this process | Do not generalize to production SurfaceFlinger. |
| Samsung Vulkan enumeration | Production ICD mapping is confirmed; full `vkEnumeratePhysicalDevices` output is not yet captured. | Partially confirmed | Capture vendor/device IDs and extensions in supported process. |
| Direct ICD loading | Linker namespace blocked `/vendor/lib64/hw`; attempt ended in SIGSEGV. | Confirmed for this approach | Do not repeat without a different bridge. |
| SGPU probe class | Memory/VM bring-up probe; explicitly submits nothing. | Confirmed from source | Not a compute or rendering test. |
| Photo Remaster compute path | Dedicated service loads Vulkan Samsung, libdrm SGPU and SGPU OpenCL and holds renderD128. | Confirmed path/correlation | Capture controlled kernel, synchronization and readback. |
| Vulkan probe class | Pipeline metadata probe; no queue, dispatch, submit, or readback. | Confirmed from source | Not a compute execution test. |
| Root/SELinux | Root plus temporary `Permissive` did not change loader result; restored to `Enforcing`. | Confirmed for experiment | Root is not namespace membership. |
| Kernel/UAPI | `sgpu_drm.h`, SGPU driver, s5e9945 DT, IOMMU/DMA-BUF paths inventoried. | Confirmed by source | File-level licensing and runtime correlation pending. |
| Custom GPU work | No custom submission or independent driver demonstrated. | Confirmed negative status | Do not advance before queue/recovery evidence. |
| ISA/compiler | Static vendor compiler/encoding infrastructure strongly evidenced; no native ISA stream captured. | Confirmed static evidence | Correlate controlled shader, binary and runtime instruction. |

## Entry criteria for the next phase

Phase 0 is complete only when the source archive has a cryptographic hash, a complete file inventory, a reviewed license inventory, a device/build identity, a firmware inventory, and a list of open questions. The first five inventory items now exist; license review and source-path correlation remain open. The next phase is platform/kernel mapping, not layer development.

## Open questions

The following questions are intentionally unresolved:

1. Which exact Xclipse revision and firmware build correspond to the SM-S721B sample?
2. Which DRM device node, UAPI, memory manager, IOMMU configuration, and queue interfaces are exposed?
3. Which parts of the Samsung source are redistributable, and which are reference-only?
4. Which Android process and linker namespace load the vendor ICD in production?
5. Which firmware components participate in boot, scheduling, reset, and command processing?
6. Can a safe, reversible compute path be observed without reusing opaque command buffers?
7. Which shader binary fields are stable across controlled inputs and revisions?

## Change discipline

Any new claim must link to a report, raw artifact, source path, or reproduction command. A test harness name alone is never evidence that the underlying GPU operation ran.

## Current five priorities

The old five-item ordering was replaced. The current priorities are: (1) complete Device Tree/platform mapping; (2) memory, IOMMU, DMA-BUF and buffer protection; (3) supported Android vendor path; (4) firmware, queues and recovery; and (5) controlled compute/shader capture. Five lower-cost read-only discoveries are listed in the same report to accelerate progress without skipping safety prerequisites.

## References

[1]: https://quickshare.samsungcloud.com/cN3RdfqvjU6y "Quick Share archive supplied for Xclipse Open Project analysis"
