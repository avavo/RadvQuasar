# RDR2 / Vulkan — historical `ERR_GFX_STATE` investigation

**Current status (13 December 2026):** this file contains October gameplay and
GPU evidence for older source profiles. The newer v0.4.9h/i watchdog reset,
v0.4.9k submission-lifetime candidate, and BC7 color report are reviewed in
the [December comparison](../rdr2-reinicio-jim-20261212.md). RDR2 has not been
tested on v0.4.9M/N, so none of the old PASS results establishes current
stability. The separate `ERR_GFX_D3D_DEFERRED_MEM` report remains
[here](../rdr2-memory-regression-20261102.md).

The source later restored the legacy drain override; the gameplay results
below remain historical.

Atualizado em 2026-10-06. O usuário reproduziu localmente no S926B/geom2,
na entrada do gameplay após as cutscenes do primeiro save. A captura de
2026-10-04 foi salva sem alterar o jogo. O erro é um sintoma genérico; a
sequência abaixo documenta os bugs isolados e seus limites, não um diagnóstico
pelo nome da janela.

**Candidato mais recente:** [perf6-r1 / auditoria](../../../data/devices/SM-S926B/2026-10-06-perf6-audit-34/RESULTS.md),
0001–0038. Lifecycle/concorrência ADPF corrigidos, build/replay e mock no S926B
PASS; serviço real/jogo/FPS não revalidados. [Mapa 0033–0037](performance-map-20261006.md).
ASTC nativo UNORM passou controles, mas na sessão de RDR2 observada as flags
estavam ausentes e o Wrapper forçava BCn: não era teste do transcode interno.

**Base anterior:** geom7 incorpora 0026–0029; o diagnóstico equivalente
passou 18 min sem erro GPU. Geom8 acrescenta BCn interno corrigido (540 casos
nativos PASS) e otimização do decoder. Artefatos restantes/FPS no RDR2 ainda
permanecem abertos após relato geom8≈lt2. Perf1 separa redução de esperas e
reproduziu ERR_GFX_STATE (TESTED / FAIL). [BCn](../../../data/devices/SM-S926B/2026-10-05-bcn-0030-28/RESULTS.md) ·
[desempenho](../../../data/devices/SM-S926B/2026-10-05-performance-0031-29/RESULTS.md).

**FPS lt2 > geom7 (relato):** [comparação dos caminhos](geom7-vs-lt2.md).
Lt2 também muda materialização para WAIT_AVAILABLE; não é só um recorder.
Causa da diferença de FPS OPEN. [Logs geom8/perf1](../../../data/devices/SM-S926B/2026-10-05-rdr2-benchmark-geom8-perf1-30/RESULTS.md)
salvos antes de retirar ADB; janela do erro parcialmente perdida por rotação.
Não alterar builds/configurações ou executar sondas junto do jogo.

[0032 ASTC](../../../quasar/radv-integration/mesa-26.3-devel/bcn-astc-20261005/README.md)
é experimento host opt-in, não fix de jogo ou de FPS. BC6H/SNORM em fallback;
qualidade e descriptor nativo 940 ainda não aprovados.

**Candidato 0026 (2026-10-05):** no geom2, todo shader com scratch (spill,
array com índice dinâmico) acessa memória errada porque o 940 executa ISA GFX11
e a base de scratch GFX11 não era programada: page fault + hang em compute e
fragment, o mesmo padrão dos timeouts do jogo. Com o 0026 as sondas ficam
idênticas ao stock. [Evidência](../../../data/devices/SM-S926B/2026-10-05-scratch-0026-23/RESULTS.md).
Com o geom4 o RDR2 trava no mesmo ponto (269 s após carregar o driver; diag3: 234 s),
um timeout e DEVICE_LOST: o 0026 não é a causa desse hang.

**Candidato 0027 (2026-10-05):** os registradores lidos no STALL do diag3, antes do reset,
são idênticos campo a campo aos do hang do GTA SA: pipeline 3D vazio, ME esperando o fence
de um flush CB/DB (`RELEASE_MEM` + `WAIT_REG_MEM`) que nunca chega. O driver da Samsung não
usa essa sequência: espera com PWS (`RELEASE_MEM`/`ACQUIRE_MEM` do GFX11), sem nenhum
`WAIT_REG_MEM`. O 0027 faz igual no 940. Sonda de barreira e regressões sem erro, mas a
sequência antiga também não trava fora do jogo: prova só no RDR2. Pacote geom5 no Download do
aparelho. [Evidência](../../../data/devices/SM-S926B/2026-10-05-rdr2-pws-0027-24/RESULTS.md).

**Candidato 0028 (2026-10-05):** o geom5 também travou (313 s). O diagnóstico `rdr2-pws1`
(marcadores do ME lidos no STALL) mostrou a ordem: scratch novo de 1,6 MB, preâmbulos recriados,
os antigos destruídos com CS pendentes, page fault no início de um preâmbulo antigo e o primeiro
hang. O kernel sgpu não segura o BO até os CS terminarem. O 0028 espera a fila antes de liberar.
Pacote geom6 no Download do aparelho.
[Evidência](../../../data/devices/SM-S926B/2026-10-05-rdr2-preamble-0028-25/RESULTS.md).

**0029 (2026-10-05): o RDR2 roda.** Os marcadores do `rdr2-lt1` mostraram o primeiro hang logo
após um dispatch de compute seguido do prefetch de shader via CP DMA (o stock nunca emite esse
prefetch). Com o prefetch desligado (`rdr2-lt2`) o jogo passou 18 min sem nenhum erro de GPU.
Pacote de produção geom7 enviado. Abertos: vegetação com triângulos errados, FPS e áudio.
[Evidência](../../../data/devices/SM-S926B/2026-10-05-rdr2-dispatch-26/RESULTS.md).

## Reprodução local e captura disponível

Captura integral privada: `quasar/build-rdr2-capture-20261004-01/`, incluindo
Wine/launcher, logcat completo (exit=0), screenshot, maps/environ, memória e
contadores. O logcat filtrado extra foi interrompido, mas o dump integral
terminou. Maps confirmam o ICD geom2 e não mostram a camada BCn extra.

- Screenshot confirma `ERR_GFX_STATE`; RDR2.exe PID 10910 ainda vivo.
- Memória GPU: 4320 BOs, 4.340.289.536 bytes, todos populados no snapshot.
- Contadores cumulativos pós-erro: GHG=2, GPF=1, GTO=1, GCF=0, GRH=0, GRF=0.
  Na última captura anterior havia GHG=1/GTO=0, mas **não existe baseline
  imediatamente antes dessa sessão**. Não atribuir automaticamente todo delta
  ao jogo. GPF=1 é histórico, não um page fault novo provado no RDR2.
- Wine termina com waits de critical section; não há primeiro VkResult/submit
  causal registrado. Memória elevada não prova OOM; nome GFX não prova GE.
- Variável capturada `WRAPPER_VK_VERSION=1.3.363`; API exposta pelo ICD e versão
  solicitada/limitada pelo Wrapper são fronteiras distintas. Não alterar isso
  durante a reprodução de uma variável.

[RDR2 diag1](../../../packages/quasar940-adrenotools/rdr2-diag1/README.md)
acrescenta o recorder diag3 e marcador de base 0025, sem HANG/serialização do
diag6 e sem companion BCn do geom3. Replay 25+2/117; controles de geometria
10/10, sem incremento dos contadores GPU. ZIP foi enviado ao Download do
telefone, sem instalação automática. Custo CPU/I/O pode afetar timing;
passar com diagnóstico não prova correção.

A tentativa com recorder começou em 2026-10-05; `READY version=diag3
baseline=0025`. PID 16432 e PID 8165 são sessões distintas. No PID 8165,
ERR_GFX_STATE foi capturado com CS 9037 pendente, GTO=1→2, reset do contexto,
timeout do guard de materialização e `VK_ERROR_DEVICE_LOST`. Sem page fault
novo registrado; pressão de memória não prova OOM. **Hang observado,
causa física OPEN**, não "fence externo que nunca sinaliza".
[Evidência local](../../../data/devices/SM-S926B/2026-10-05-rdr2-diag1-20/RESULTS.md).

O [diag2](../../../packages/quasar940-adrenotools/rdr2-diag2/README.md) é
um A/B de uma variável: esperar existência do fence no guard do winsys,
não sua conclusão. Controles nativos confirmam a mudança, mas **não resolveu
o hang**: timeouts repetidos, 1–0 FPS relatado e novo page fault nessa
tentativa, ainda sem a janela ERR_GFX_STATE segundo o usuário.
[Resultado/indício de lifetime](../../../data/devices/SM-S926B/2026-10-05-rdr2-sync-ab-21/RESULTS.md).
O endereço do fault posterior coincide, nos 48 bits baixos, com o BO de
preâmbulo destruído com trabalho pendente. Isso vem após os primeiros
timeouts; não atribuir a ele a causa inicial sem reproducer.
A tentativa nativa de crescimento ficou sem resultado e foi seguida de
reboot confirmado. Está suspensa, não será repetida como regressão.
[Revisão do contrato SGPU e inspeção sem dispatch](../../../data/devices/SM-S926B/2026-10-05-rdr2-sync-ab-21/kernel-lifetime-review.md):
submit do kernel disponível não anexa fence aos BOs; scratch compilado existe,
mas a comparação do preâmbulo Samsung ainda não alcançou o dispatch.
São pistas separadas; **timeout/1–0 FPS não corrigidos**.
Não confundir o outro erro referido pelo usuário como "vpi", ainda sem
mensagem exata, com essa captura do ERR_GFX_STATE.
O restante deste documento preserva a auditoria arquitetural anterior.

## O que sabemos

- Relato externo, repassado pelo usuário: RDR2 em **Vulkan**, em outro
  aparelho, falhou com `ERR_GFX_STATE` no geom1 e no geom2. Geom2 durou mais.
- Modelo do aparelho, cenário, duração e logs causais não disponíveis.
  Não atribuir esse relato ao S926B conectado nem aos seus contadores.
- Maior duração não prova que o alinhamento LDS resolveu parte desse erro:
  não há repetição controlada nem registro dos shaders usados pelo jogo.
- O jogo foi instalado e reproduzido localmente posteriormente; ver a captura
  acima. O relato externo continua separado, sem logs do colaborador.

`ERR_GFX_STATE` é a mensagem da aplicação, não um código `VkResult`, um
registrador AMD ou uma indicação do `gfx_level` correto. O nome coloca
gráficos como prioridade de investigação, mas não distingue compilação,
estado de pipeline, memória, submit/sincronização ou apresentação.
A [página oficial da Rockstar](https://support.rockstargames.com/articles/7n3mPnDq5ld6M6KIXboneC/red-dead-redemption-2-on-pc-crashing-with-err-gfx-state-error)
também trata esse erro com diferentes medidas de diagnóstico; não atribui
uma causa única. Suas instruções para Windows de desktop não constituem
um fix do Quasar/Winlator.

## Caminho esperado

```text
RDR2.exe, renderizador Vulkan
  → vulkan-1 / winevulkan (ABI Windows, handles e superfícies)
  → driver gráfico do Wine / loader Vulkan do host
  → Wrapper + camadas do launcher / carregamento por adrenotools
  → ICD Quasar (RADV modificado)
      SPIR-V → NIR → ACO → ISA Xclipse
      command buffers → PM4 → winsys → kernel sgpu → GPU
  → acquire/present e swapchain do Wrapper → composição Android
```

Isso descreve a arquitetura esperada, não uma captura do aparelho externo.
O [código primário do Wine](https://github.com/wine-mirror/wine/blob/master/dlls/winevulkan/vulkan.c)
mostra a obtenção do driver Vulkan e o encaminhamento de criação de instância
e comandos ao host. O master consultado é referência arquitetural, não a
versão certificada do Wine do teste externo.

**Não passa por DXVK/vkd3d para traduzir o renderizador Vulkan.** Desligar GPL
em `dxvk.conf` não diagnostica esse caminho. Graphics usa ACO, não o encoder
XIR próprio. Compute também usa ACO por padrão; `RADV_QUASAR_INSTALL` é
opt-in, limitado e fail-closed (`radv_pipeline_compute.c`). Não ativá-lo
globalmente para tentar consertar um jogo.

## Cruzamento com os bugs GFX já encontrados

O 940 não pode ser tratado globalmente como uma geração AMD única:
`gfx_level` continua GFX10_3; `gfx11_shader_core`/`desc_gfx_level` selecionam
ISA e descritores GFX11; `gfx11_ge` seleciona caminhos de geometria do 940.
Essa separação é relevante para todos os estágios abaixo.

| Prioridade de revisão | Defeito comprovado no port / caminho atual | Situação para RDR2 |
| --- | --- | --- |
| GE, GS, tessellation e rings | [0025](../../../quasar/radv-integration/mesa-26.3-devel/geometry-ngg-only-20261004/README.md): NGG, wave32, ponteiros HS/GS, XFB e queries; geom2 alinha a base LDS a 8 B | **OPEN**: não sabemos se o jogo usa os casos corrigidos ou outra combinação |
| ISA e hazards de shaders | [0020](../../../quasar/radv-integration/mesa-26.3-devel/vopd-capability-20261002/README.md) impede VOPD não suportado; [0021](../../../quasar/radv-integration/mesa-26.3-devel/delay-capability-20261002/README.md) respeita `no_delay_alu` | **PROVEN nas sondas**, não cobertura de todos os shaders do jogo |
| Vertex input/prolog e pipeline state | [0022](../../../quasar/radv-integration/mesa-26.3-devel/vertex-prolog-desc-20261002/README.md) usa formatos do descriptor level correto | Regressões preservadas; estados/draws do RDR2 **NOT TESTED** |
| Barriers, partial flush, RELEASE_MEM e submit | [0023](../../../quasar/radv-integration/mesa-26.3-devel/fix-hang-940-20261003/README.md) aplica partial flush por draw/dispatch no 940 | Workaround validado em janelas de outros jogos; estabilidade do RDR2 **OPEN** |
| Texturas, imports e endereços | [0018](../../../quasar/radv-integration/mesa-26.3-devel/gta-import-va32-20261001/README.md) corrige VA32 importado; [0024](../../../quasar/radv-integration/mesa-26.3-devel/wrapper-driver-id-20261003/README.md) preserva BC1–BC3 nativos sob Wrapper | Esses fixes não cobrem toda memória ou todos os formatos |

Todos estão na composição do geom2. A precedência acima é uma **prioridade
de auditoria baseada no histórico**, não probabilidade causal comprovada.
Não confundir GFX (pipeline inteiro/ring) com GE (geometry engine).

O alinhamento novo tem causa **PROVEN nos dois reproducers nativos**:
uma leitura LDS de 64 bits declarada alinhada a 8 recebia bases 1700/60 B.
Padding de 4 B corrigiu dados/índices. Não há evidência para chamar isso de
causa do RDR2. `RADV_XCLIPSE_GE_WAVE64=1` não é solução: GS rasterizando
pode voltar a travar nesse modo. Trocar todo `gfx_level` para GFX11 também
alteraria PM4, memória, formatos e outros blocos ainda híbridos.

## Outras fronteiras revisadas

**Capabilities / negociação — medido, não promessa geral.** Vulkan
**1.4.363** no dispositivo geom2, direto e via Wrapper Ludashi. A lista muda
de **223** extensões no ICD para **209** no Wrapper, com remoção de 23 e
adição de 9. WSI/swapchain de desktop aparecem pelo Wrapper, não pelo ICD
Android direto. O Wine ainda é outra fronteira de conversão/filtragem.
[Listas medidas](../../../data/devices/SM-S926B/2026-10-04-geometry-0025-closure-16/RESULTS.md).
O requisito do usuário de 227 permanece **OPEN**. Não sabemos a lista de
extensões/features efetivamente pedida pelo RDR2, e contagem não substitui
suporte às features, formatos, limites e entrypoints solicitados.

**Memória / streaming — OPEN para carga prolongada.** O port usa UMA/GTT e
expõe tipos device-local/host-visible; import externo tem restrições próprias.
VA de 32 bits de um BO não implica jogo de 32 bits: mesmo uma aplicação x64
pode usar esses recursos. Testes pequenos de BO/import/readback não provam
residência, lifetime, budget ou reclaim durante streaming pesado. Não há
evidência de OOM, reclaim ou page fault do RDR2; não aumentar heaps/limites
anunciados ou remover guardas para tentar encobrir a mensagem.

**Shaders e features menos cobertas — NOT TESTED.** As sondas 0025 cobrem
GS/TES específicos, não todas as topologias, streams, instâncias, atomics,
subgroups e trocas de pipeline. Extensões de ray tracing constam da lista
medida, mas não foram validadas nesta rodada; mesh/task também não. Não
presumir que o RDR2 usa qualquer uma delas sem observar a negociação/shaders.

**Queues / sincronização — SUPPORTED no código, cobertura parcial.** Há
caminhos distintos de preamble/rings, waits e submit. O winsys distingue
falha de memória (`-ENOMEM`), contexto perdido inocente (`-ECANCELED`),
soft recovery (`-ENODATA`) e hard recovery (`-ETIME`); estes três últimos
viram `VK_ERROR_DEVICE_LOST`. Isso torna importante guardar o **primeiro
erro**, não só a mensagem final. Não chamar todo erro de submit de OOM ou
todo fence externo atrasado de shader quebrado.

**Apresentação — OPEN para o cenário real.** Os testes Wrapper anteriores
comprovam apresentação no seu subconjunto, não toda combinação de acquire,
present, imagens em voo e recriação de swapchain. O wrapper participa do
caminho de sincronização e importação. Uma falha após apresentar muitos
frames não exclui esses componentes nem prova geometry engine.

## Fontes locais auditadas

Árvore `mesa263-visual5-src`, base Mesa `e1f3f372` + série/propostas até 0025;
[replay geom2: 25 patches / 109 arquivos](../../../data/devices/SM-S926B/2026-10-04-geometry-0025-closure-16/replay-geom2.json).
Principais pontos:

- `src/amd/common/ac_gpu_info.c`: identidade 940, register map e separação de ISA/descritores.
- `src/amd/vulkan/radv_physical_device.c`: features, limites, tipos de memória,
  gates de queues/mesh/RT e `gfx11_ge`.
- `radv_shader.c`, `radv_shader_info.c`, `radv_shader_args.c`,
  `radv_pipeline_graphics.c`, `nir/radv_nir_lower_abi.c`: opções ACO, layout
  LDS/SGPR e ponteiros de rings. `radv_pipeline_compute.c`: gate opt-in.
- `radv_cmd_buffer.c`, `radv_cs.c`, `radv_query.c`, `radv_queue.c`: estado,
  XFB/queries, preambles, flush e submissão.
- `winsys/amdgpu/radv_amdgpu_bo.c`, `radv_amdgpu_cs.c`: BO/VA e códigos de erro.
- `radv_wsi.h` e listas reais do loader/Wrapper: fronteira de apresentação.

Ler um branch `gfx_level >= GFX11` remanescente não prova um bug: há blocos
que devem continuar GFX10_3. Nesta revisão não identificamos uma nova
violação causal suficiente para aplicar outro patch de driver.

## Método da rodada local

Revisão adicional pedida pelo usuário: [BC1–BC3, controle concluído](../../../data/devices/SM-S926B/2026-10-04-bcn-native-closure-18/RESULTS.md).
120 pares nativos idênticos ao Samsung, com camada original, no subconjunto
testado. Não estabelece a textura/formato
que o RDR2 usa no ponto de falha, não elimina outras combinações BC e não
constitui correção do `ERR_GFX_STATE`.

1. Reproduzir localmente com geom2 e Vulkan, preservando as configurações.
   Registrar se falha ao criar dispositivo/pipeline, carregar ou em gameplay.
2. Guardar o primeiro erro Wine/Vulkan/RADV, os contadores GPU antes/depois
   e memória por processo. Só ampliar a captura quando o erro apontar o estágio.
3. Se houver DEVICE_LOST/TDR, capturar o submit/draw/shader e o contexto
   relevante. Se houver OOM ou falha de pipeline/WSI, seguir esse ramo.
   Não ativar diag6 inteiro automaticamente: muda timing e serialização.
4. Fazer o menor A/B indicado pela evidência e confirmar no reproducer;
   não desligar várias features ou apagar todos os caches de uma vez.
5. Comparar stock quando ele conseguir executar a mesma API/cenário;
   depois validar a correção e as regressões do caminho alterado.

**Snapshot geom2–diag3 (histórico):** FAIL local com hang/reset/DEVICE_LOST capturado. Primeiro erro
observável identificado; shader/draw/causa física OPEN. Diag2 corrigiu o bloqueio
indevido no controle nativo, mas falhou em resolver os timeouts/1–0 FPS.
O reproducer de crescimento/lifetime está suspenso: reboot confirmado sem
resultado recuperável, causalidade OPEN. Não repetir para obter mais logs.
O teste seguinte naquela etapa foi o [diag3](../../../packages/quasar940-adrenotools/rdr2-diag3/README.md)
contra o pacote exato 920 old do usuário, mantendo o cenário/configuração.
Diag3 salvou primeiro GTO e 65 blobs no jogo; primeiro CS pendente 12707,
dependências copiadas sinalizadas, sem queue wait. O hang permanece.
O 920 old abortou antes do gameplay por opção SC waterfall desconhecida;
desligar a injeção via `WRAPPER_SC_OPTIONS=0` é controle pendente, não fix
do Quasar. [Captura e limite da comparação](../../../data/devices/SM-S926B/2026-10-05-rdr2-diag3-capture-22/RESULTS.md).
