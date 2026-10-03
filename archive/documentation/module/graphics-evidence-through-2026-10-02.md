# Caminho gráfico no Xclipse 940 — tabela de evidência

> Histórico integral arquivado em 2026-10-03; [estado vigente](../../../docs/current-status.md).

Atualizado em 2026-10-01. Aparelhos (mesmo SoC Exynos 2400, `s5e9945`,
Xclipse 940): SM-S926B (`RQCWC05E23D`, P1–P6.9) e SM-S721B (`RZCXC011D1J`,
P6.9c em diante). `chip_rev=0x02600200`, `model=940`, `gfx_level=13`
(GFX10_3) com `gfx11_shader_core=1` e `desc_gfx_level=14` (GFX11). O layout
real dos registradores é híbrido **por registro**, não "núcleo GFX11 atrás de
CP GFX10.3": ver a [auditoria de layout](../../../quasar/docs/register-layout-audit-20260927.md).

Estados: `PROVEN` (medido no aparelho), `IMPLEMENTED` (existe, não provado),
`ANALYZED` (lido no código/trace, não executado), `UNKNOWN`, `UNSUPPORTED`.

Nada aqui é `PROVEN` sem uma linha de saída do aparelho que o sustente.

**Última rodada (§0zh): 0019 + diag2.** Cuphead diag1 FAIL: sync.materialize
ETIME ~5,08 s, artefato constante. Memória sob pressão; leak/causa OPEN.
0019 corrige pool esgotado/cleanup/arena e elimina crash CPU do probe BCn;
40 readbacks/256 MiB extras PASS, 220/220 versus 0018, 210/220 stock.
Não atribuir o timeout GPU ao crash CPU. Gameplay/visual 0019/diag2 ainda
NOT TESTED; ZIP diag2 enviado ao Download do S926B para teste do usuário.
[Evidência vigente](../../../data/devices/SM-S926B/2026-10-01-cuphead-pool-06/RESULTS.md).

**Estado atual: 0001–0016 nos dois aparelhos; 0017–0019 validados nativamente no S926B.**
O caminho gráfico funciona. A bateria `vk-scenes` dá 210/220 resultados idênticos byte a byte
ao driver Samsung, com as mesmas 10 diferenças no S721B e no S926B (nenhuma é
bug do driver, §0w), e testes DX9–DX12, Vulkan e OpenGL (Zink) rodam na tela
no GameNative (§0x, S721B). A variabilidade de P6.2–P6.9 tinha uma causa só: o
bloco Samsung `CVC_*` não inicializado (§0t), confirmada no S926B (§0y). As
seções §0b–§0s são histórico de bring-up; várias conclusões delas foram
corrigidas depois e têm nota no início da seção.

**P7.2 (§0z): compatibilidade completa OPEN.** Novos probes nativos no S926B
encontram TF/counter/query FAIL e compute-image padrão FAIL/wave64 PASS;
57 cenas não cobriam esses caminhos. Sem alteração no ICD, nem regressão:
210/220 contra stock, 220/220 contra o Quasar anterior. 32 bits/WoW64 adiado.

**P71f (§0za): política p71e integrada no 0017**, RMILAYOUT=1 preservado.
API/GPU transfers, AHB e regressão passam; gameplay/FPS estável no S926B não provado.
[Fix e evidência](../../../data/devices/SM-S926B/2026-10-01-p71f-memory-fix-01/RESULTS.md).

**P7.1e (§0zb):** TestD3D x86/DX9 55–60 fps em auto no S721B, com p71e
original, Proton 10 ARM64EC e DXVK 2.7.1. Ganho atribuído ao fix de memória
incorporado no 0017; fonte original agora disponível, sem teste de FPS
do nosso ZIP. [Revisão e limites](../../../quasar/docs/p71e-source-review-20261001.md).

**GTA SA (§0zc–§0zd): TESTED / FAIL com 0017/r2 no S926B.** DXVK info confirma
device loss em dois lançamentos. Samsung capturado continua após reset D3D9;
Present/BadImplementation existe nos dois. No baseline, descriptor buffers:
Quasar=1/Samsung=0. O teste posterior off no 0018 também falhou (§0ze).

**0018 (§0ze): import FD na janela GPU 32-bit PROVEN.** Descriptor matrix
13 PASS/1 SKIP; 220/220 contra 0017, 210/220 stock, ABI/P6/AHB intactos.
GTA retestado com 0018: **FAIL com descriptorBuffer=1 e =0 efetivo**.
Off sozinho não resolve. O controle auto × opaque posterior também falhou.
As notas §0zc–§0zd são snapshots anteriores a esse teste.

**diag1: opaque/off TESTED / FAIL; observabilidade IMPLEMENTED / NOT PROVEN.**
Device loss 12,082 s após reset com opaque/descriptorBuffer=0 confirmado.
Pacote diagnóstico separado, ring 256 eventos, dump da primeira falha
submit/sync/device loss com retorno bruto/errno/duração, handles/IBs e origem.
Compilação, ZIP, replay 18+1/105, seis testes parser e logger CPU/coletor no
S926B PASS. Execução ICD/GTA NOT TESTED. Não é fix nem PASS GPU do
addon. Produção 0001–0018 e regressão anterior preservadas.
[Captura, fonte e limites](../../../data/devices/SM-S926B/2026-10-01-gta-diag1-04/RESULTS.md).

## 0. Onde o triângulo morre (medido)

`VK_QUERY_TYPE_PIPELINE_STATISTICS` no próprio draw, com o ACO:

```
ia_vertices=3  vs_invocations=3  clip_invocations=1  fs_invocations=0
```

Os três vértices entram, o vertex shader roda nas três invocações, e o clipper
recebe e produz **uma** primitiva. No resultado reproduzível, nenhum fragmento
é gerado: o triângulo morre entre o clipper e a rasterização, antes de qualquer
escrita de cor. §0k registra uma exceção isolada de 312 invocações, ainda sem
pixels e não reproduzível; ela não muda o estado `NOT PROVEN`.

Isso reordena tudo o que vem abaixo: o color attachment e o descritor de imagem
são problemas reais e medidos. A captura posterior mostrou que há duas frentes:
o caminho reproduzível não produz fragmentos e, na exceção intermitente em que
produziu, o color write/readback continuou zerado.

Estado do harness: viewport `0,0,64,64` com depth `0..1`, scissor igual,
`polygonMode=FILL`, `cullMode=NONE` (elimina culling), vértices em NDC
`(-0.75,-0.75) (0.75,-0.75) (0.0,0.75)`, que mapeiam exatamente para os pixels
que a verificação espera. Não é erro de entrada.

Medido e sem efeito sobre `fs_invocations=0`:

| Knob | Hipótese | Resultado |
| --- | --- | --- |
| `RADV_XCLIPSE_HAS_CLEARSTATE=0` | RADV pula `PA_SC_VPORT_SCISSOR_*`/ZMIN/ZMAX confiando no CLEAR_STATE; o PAL escreve tudo | `fs_invocations=0` |
| `RADV_DEBUG=nonggc` | NGG culling descartando a primitiva | `fs_invocations=0` |
| `RADV_DEBUG=nodcc`, `nofastclears` | compressão de framebuffer | `fs_invocations=0` |
| `QUASAR_BIG_TRIANGLE=1` | coordenadas/escala/winding | `fs_invocations=0` com um triângulo 8× a viewport |

O knob de CLEAR_STATE foi confirmado ativo, não presumido:
`[XCLIPSE] has_clear_state 1 -> 0 (from env)` e `GRAPHICS preamble
has_clear_state=0`.

Estado do pipeline conferido no harness e correto, para não ser revisitado:
`rasterizationSamples=1` igual no render pass e na imagem, `pSampleMask=NULL`
(todos os bits), `colorWriteMask` com os quatro componentes, blend anexado,
`VK_FORMAT_R8G8B8A8_UNORM`, `primitiveTopology` triangle list.

`RADV_DEBUG=nongg` (caminho legacy, sem NGG) cria o pipeline
(`vkCreateGraphicsPipelines=VK_SUCCESS`) e depois não retorna: 180 s sem chegar
às estatísticas. O processo fica em estado `R`, consumindo CPU, e morre com
`kill -9` — não é hang de kernel esperando fence. Fica `UNKNOWN`, e sugere que
o caminho NGG não é opcional aqui.

## 1. O que foi isolado antes disso

**O acesso a imagens por descritor retorna zeros neste aparelho, com o RADV/ACO
padrão.** Buffers funcionam. É um defeito real e reproduzido, mas §0 mostra que
ele não explica sozinho o primeiro triângulo: normalmente o draw nem chega a
produzir fragmentos e, numa execução isolada que chegou, ainda não escreveu
pixels.

O que vale para as duas frentes: falha **também com o ACO**, logo nada disso é
limitação do compilador Quasar.

## 2. Matriz de evidência

| # | Comportamento | Estado | Evidência no aparelho |
| --- | --- | --- | --- |
| 1 | Submissão gráfica executa (fila 0, `qf=0`) | `PROVEN` | `command_status_word=0x12345678` em todos os modos |
| 2 | `vkCmdFillBuffer` (CP DMA) escreve | `PROVEN` | mesma palavra, sem render pass nem pipeline |
| 3 | Escrita GPU em **buffer** | `PROVEN` | `fill` + compute SSBO (matriz compute) |
| 4 | Escrita GPU em **memória de imagem** via buffer aliado | `PROVEN` | `image_direct nonzero_bytes=16384 first=204080ff` |
| 5 | Leitura GPU de **memória de imagem** via descritor de **buffer** | `PROVEN` | `black_pixels=4096` — 4096/4096 corretos |
| 6 | Leitura GPU via descritor de **imagem** | `UNSUPPORTED` | `image_read_back nonzero_bytes=0 of 16384` com a memória cheia |
| 7 | `loadOp=CLEAR` do render pass tem efeito | `UNSUPPORTED` | `image_direct nonzero_bytes=0` após o render pass |
| 8 | `vkCmdClearColorImage` tem efeito | `UNSUPPORTED` | `image_direct nonzero_bytes=0` (meta shader) |
| 9 | `vkCmdCopyImageToBuffer` | `UNSUPPORTED` | `route=COMPUTE`, shader emitido, resultado zeros |
| 10 | Pipeline gráfico é criado | `PROVEN` | `vkCreateGraphicsPipelines=VK_SUCCESS`, `vertex_stride=8` |
| 11 | Layout de superfície da imagem | `PROVEN` | linear `pitch=256 size=16384`; optimal `swizzle=22 size=16384` |
| 12 | Metadata de tiling no kernel | `ANALYZED` | aplicado em optimal, pulado em linear (ver §4) |
| 13 | Draw produz pixels | `UNSUPPORTED` | `image_pixels red=0 inside_red=0 of 1152`, lido pela CPU |
| 14 | Pixel dentro do triângulo difere do de fora | `UNSUPPORTED` | `inside(32,20)=000000ff outside(0,0)=000000ff` |

## 3. Como (6) foi isolado

Três medições sobre a **mesma alocação**, no **mesmo command buffer**, na
**mesma fila**:

1. CPU escreve a imagem linear e relê: `nonzero_bytes=4096 first=000000ff`.
   A memória aceita e mantém dados.
2. `VkBuffer` ligado à **mesma** `VkDeviceMemory`, copiado pela GPU com
   descritor de buffer: `black_pixels=4096`. A GPU **alcança** essa memória.
3. A mesma memória enchida pela GPU (`0xff804020` em 16384 bytes, confirmado
   pela CPU) e lida pelo caminho de imagem: `nonzero_bytes=0`.

O que muda entre (2) e (3) é só o tipo de descritor. Logo o defeito está no
acesso por imagem, não na memória, nem na fila, nem na submissão.

Descartados por medição:

- **swizzle/tiling errado** — produziria bytes embaralhados, não zeros; e
  `tiling=optimal` (com metadata) dá o mesmo zero;
- **metadata ausente** — optimal aplica (`Force-set ... swizzle=22`) e falha;
- **formato de descritor** — `RADV_XCLIPSE_DESCGFX` 10 e 11 medidos; 10 grava
  fora do range (`guard_violations=8`), 11 mantém as guardas e ambos leem zero;
- **`ITERATE_256`** — `RADV_XCLIPSE_TEXIT256=1` medido, sem efeito.

**Não descartado:** endereço errado no descritor. Uma versão anterior deste
documento dizia que o teste (3) o eliminava, porque a alocação estava cheia. Isso
está errado: se o descritor aponta para **fora** da alocação, ele lê outra página
zerada, e o resultado é o mesmo zero. Distinguir isso exige ler o descritor que o
hardware recebe — ver §5.

## 3b. Uma armadilha de medição, registrada

Ler o color attachment logo depois do render pass por `vkCmdCopyBuffer` a partir
de um buffer aliado **não é confiável**: o color backend escreve por caches que a
barreira usada não drena, e a mesma linha de comando produziu totais diferentes
entre execuções (`nonzero_bytes` 16384, 2304 e 4096 para o mesmo modo). Duas
conclusões intermediárias foram tiradas desses números — inclusive um "1152 × 2
bytes, logo o triângulo está lá" — e **não se sustentam**.

A leitura confiável é a CPU lendo a memória `HOST_COHERENT` da imagem linear
depois de `vkQueueWaitIdle`, contando pixels em vez de somando bytes. Feito
assim: `red=0`, `inside_red=0 of 1152`, e o pixel do centro do triângulo igual ao
de fora. O draw não produz pixels.

Regra que fica: contar o que se quer afirmar, não somar um proxy.

## 4. Sobre a hipótese "é o Android"

O Android **impõe** uma restrição real, documentada no próprio overlay: o DPU
Samsung lê `tiling_flags` do gralloc e, ao buscar um buffer de scanout como
tiled, o aparelho reinicia. Por isso `radv_BindImageMemory2` pula
`radv_image_bo_set_metadata()` em toda imagem linear.

Essa restrição explica o *skip*, não os zeros:

- a nossa imagem é offscreen (`usage=0x13`: color attachment + transfer
  src/dst), sem scanout — o DPU nunca a vê;
- com `tiling=optimal` o metadata **é** aplicado e a leitura por imagem
  continua retornando zeros.

Fica registrado como `ANALYZED`, com uma afirmação do overlay que a medição
contradiz: o comentário diz "Linear images need no metadata for the texture
unit", e a unidade de textura não lê a imagem linear. Se o metadata for a causa,
o skip é indiscriminado (não distingue offscreen de scanout) — mas o caso
optimal mostra que sozinho ele não explica.

## 5. Instrumentação

O overlay tem trace em logcat (tag `RADV_XCLIPSE`), habilitado com:

```
adb shell setprop debug.radv_xclipse_log 2
```

Um defeito encontrado: o bloco `[TEX_DESC]`, que dumparia os 8 dwords do
descritor de imagem, está dentro de `else if (gfx_level == GFX9)` e protegido
por `if (gfx_level >= GFX10)` — inalcançável. É o dump que fecharia §6, e
precisa ser movido para o braço GFX10+ de `ac_set_mutable_tex_desc_fields()`.

## 0b. Causa raiz encontrada por leitura de código (2026-09-22)

Clonado o Mesa no commit exato (`e1f3f372c4a661cd0e71a0cdafc4d469d56ecf35`) e
aplicado o overlay para ler a árvore real em vez do diff cru. Confirmado com
`grep` na árvore inteira, não em uma amostra:

```
ac_titan_remap_dw(   -- 1 chamador: ac_pm4.c, dentro de ac_pm4_set_reg()
ac_titan_check_run(  -- 0 chamadores
ac_titan_regmap_active -- lido em 3 arquivos: ac_gpu_info.c, ac_pm4.c,
                          ac_titan_regmap.h; nunca em ac_cmdbuf.h
```

`ac_pm4_set_reg()` monta o **preâmbulo persistente** (border color, endereços
fixos — o que os logs `[GFX PREAMBLE]`/`[COMPUTE PREAMBLE]` mostram). Todo
registrador de contexto **por draw** — viewport, scissor, `CB_COLOR0_BASE`, o
bloco `PA_CL`/`PA_SU`/`CB`/`DB` inteiro — é emitido por
`radeon_set_context_reg[_seq]()`, que em `src/amd/common/ac_cmdbuf.h` expande
para `__ac_cmdbuf_set_reg_seq()`. Essa macro calcula
`((reg) - prefix_name##_REG_OFFSET) >> 2` e emite o dword **sem chamar o
remap**, apesar de o cabeçalho já incluir `ac_titan_regmap.h` e ter um
comentário próprio antecipando o uso (`"__ac_cmdbuf_set_reg_seq() has no
device pointer; assumes one GPU per process"`).

Confirmado em `radv_emit_scissor_state()`
(`src/amd/vulkan/radv_cmd_buffer.c:4709`): `radeon_set_context_reg_seq(
R_028250_PA_SC_VPORT_SCISSOR_0_TL, ...)` direto no `cmd_buffer->cs`, sem
qualquer chamada de remap no caminho.

`ac_titan_check_run()` — o detector de "run que se espalha" que o próprio
comentário do cabeçalho descreve como o mecanismo para essa macro reportar
quando um run contíguo de GFX10_3 não permanece contíguo no espaço do TITAN —
está implementado, com `ac_titan_report_split_run()` definida em
`ac_gpu_info.c` e `ac_xclipse_runcheck()` definida em `ac_cmdbuf.c`. A cadeia
inteira compila e linka; só nunca foi chamada.

Isso explica cada sintoma medido, sem precisar de nova hipótese:

- `vs_invocations=3`, `clip_invocations=1`: os registradores SH usados pelo
  vertex shader aparentemente coincidem entre GFX10_3 e TITAN nessa faixa (ou
  não colidem no nível medido), então o shader roda;
- `fs_invocations=0`: o registrador real de scissor/viewport-clip do scan
  converter, na silício do TITAN, nunca recebe o valor que o RADV calculou —
  o dword sai no endereço GFX10_3, que o TITAN decodifica como outro
  registrador (ou um buraco não mapeado), deixando o scissor/clip real em
  reset;
- o log `[DRAW]` mostra `disc=0 cull=0 vp=0,0 64x64 sc=0,0 64x64` corretos
  porque reflete a contabilidade do **RADV**, não o que o silício recebeu;
- compute funciona porque os registradores SH usados por `COMPUTE_PGM_*` e
  pelo `COMPUTE_USER_DATA_*` aparentemente não colidem nessa faixa — e o
  acesso a imagem por descritor (§1) é um defeito separado, na unidade de
  textura, não neste caminho de registrador de contexto.

### O fix

Em `src/amd/common/ac_cmdbuf.h`, `__ac_cmdbuf_set_reg_seq()` passou a chamar
`ac_titan_check_run()` (reporta se o run se espalha) e `ac_titan_remap_dw()`
no dword inicial do run — exatamente o que `ac_pm4_set_reg()` já faz para o
preâmbulo. Nenhuma tabela nova, nenhuma lógica nova: só a fiação que faltava.
`ac_titan_remap_dw()` já retorna o dword sem alteração para qualquer `base`
que não seja `SI_CONTEXT_REG_OFFSET`/`SI_SH_REG_OFFSET` (e `UCONFIG` só com
`kmap_level >= 3`), e já checa `ac_titan_regmap_active` internamente — chamar
incondicionalmente é seguro para CONFIG/UCONFIG e para um chip não-TITAN.

## 0c. Correção: o fix não causou o DEVICE_LOST medido, e o gate é 530-only

Rodado no aparelho, o fix (identico ao de §0b) produziu `vkGetQueryPoolResults(stats)=DEVICE_LOST`.
Antes de atribuir isso ao fix, a leitura do código mostra que **não pode ser** essa a causa: o
bloco que ativa `ac_titan_regmap_active` está gated a `info->xclipse_model == AC_XCLIPSE_530`
(`ac_gpu_info.c`), e o boot log do próprio teste **nunca** imprime `"[XCLIPSE] TITAN suppress="`
nem `"family -> CHIP_TITAN"` — as duas linhas que só existem dentro desse bloco. No S926B
(`AC_XCLIPSE_940`), esse gate nunca dispara, `ac_titan_regmap_active` fica `false`, e
`ac_titan_remap_dw()`/`ac_titan_check_run()` retornam o dword sem alteração (primeira linha de
cada função: `if (!ac_titan_regmap_active) return dw;`). **O fix foi inerte no nosso hardware,
antes e depois do `DEVICE_LOST`.**

A causa do `DEVICE_LOST` continua `UNKNOWN` — provavelmente relacionada à consulta
`VK_QUERY_TYPE_PIPELINE_STATISTICS` especificamente, ou a alguma condição transitória depois de
várias submissões seguidas nesta sessão. Não investigada mais a fundo porque não bloqueia nada:
o dispositivo se recupera sozinho (confirmado rodando o ICD antigo, comprovado, logo em seguida).

Isso muda o que "consertar" significa aqui. A tabela do TITAN nunca foi medida no nosso chip — e
nem *pode* ativar nele pelo gate atual. Ligá-la não teria dado o triângulo mesmo que funcionasse,
porque descreve um SoC diferente (ver §0d).

## 0d. Titan (530) não é o nosso chip — criado Magellan (940) como identidade própria

`src/amd/common/amd_family.h`, comentário do próprio overlay:

```
CHIP_TITAN,          /* Xclipse 530, Exynos 1480  (MGFX1 MID) */
```

E em `ac_gpu_info.c`, a tabela de detecção documenta os dois tiers conhecidos por MOD/GEN:

```
s5e9925 (S22U, Xclipse 920)  chip_rev 0x00600201  gen 0 mod 0x60  kernel family 144 VGH
s5e8845 (A55,  Xclipse 530)  chip_rev 0x01300100  gen 1 mod 0x30  kernel family 147 MGFX
s5e9945 (S24+, Xclipse 940)  chip_rev 0x02600200  gen 2 mod 0x60  kernel family 147 MGFX
```

`gen 1 mod 0x60` seria VIKING (sem dispositivo para testar); `gen 1 mod 0x30` é TITAN (530). O
nosso device mede **`gen 2 mod 0x60`** — nem um nem outro. É uma terceira combinação, sem tabela
de registradores medida para ela em lugar nenhum deste overlay. O comentário do próprio
`ac_titan_regmap.h` confirma a proveniência: *"Measured by running the same probe through the
vendor driver on a 920 (VOYAGER) and a 530 (TITAN)"* — nunca num 940.

Aplicar a tabela do TITAN ao nosso chip seria exatamente a extrapolação que as regras do projeto
proíbem (`Xclipse 920 é referência arquitetural, não configuração 940 pronta` — e o mesmo vale
para o 530). Por pedido explícito, criamos **Magellan** como identidade própria do projeto para o
Xclipse 940/Exynos 2400/S926B, separada de Titan (530) e de Van Gogh (920, usado como stand-in de
family por causa do PCI ID compartilhado 0x73a0):

- `CHIP_MAGELLAN` — novo valor em `enum radeon_family`, ao lado de `CHIP_TITAN`;
- `ac_magellan_regmap.h` — arquivo novo, estrutura paralela a `ac_titan_regmap.h`, mas **toda
  entrada é identidade** (`ac_magellan_ctx_dw`/`sh_dw` retornam o dword sem alteração) até existir
  medição real no S926B. Nada nele reaproveita os números do Titan;
- gate em `ac_gpu_info.c`: `if (info->xclipse_model == AC_XCLIPSE_940)`, com
  `RADV_XCLIPSE_MAGELLAN`/`debug.radv_xclipse_magellan` como knob opt-in — **desligado por padrão**,
  e a própria atribuição de `info->family` fica atrás do knob, não incondicional, porque mudar
  `family` sem querer alteraria os dois `switch` que dependem dele (nome de ISA, `pc_lines`) para
  todo teste de compute já provado. Ligado ou desligado, o comportamento medido não muda hoje,
  porque a tabela é identidade;
- `ac_cmdbuf.h` passa a chamar um dispatcher (`ac_xclipse_remap_dw`/`ac_xclipse_check_run`) que
  encadeia Titan e Magellan — no máximo um dos dois é ativo por processo, e cada função já checa
  sua própria flag `_active` internamente.

Isso não resolve o triângulo — não pode, dado que a tabela é vazia por construção. Estabelece a
identidade e a infraestrutura para uma medição futura no S926B, sem repetir a extrapolação entre
chips que já causou confusão uma vez nesta investigação.

## 0e. Build recompilado e verificado no host; aparelho desconectado

Recompilado com o `ac_magellan_regmap.h` novo: `231/231`, link limpo, zero warnings. Verificado
num worktree Git isolado que o patch reforjado (`0001-xclipse940-quasar.patch`, 90 arquivos)
aplica de forma limpa sobre o commit `e1f3f372c4a661cd0e71a0cdafc4d469d56ecf35` e compila sozinho —
não depende de nada residual da árvore de trabalho. `check-radv-overlay.sh` (via `zig cc` como
compilador host, já que este host não tem `cc` nativo) reporta `radv_overlay_check=PASS`.

**Não verificado no aparelho.** O S926B parou de responder por USB (`adb devices` vazio,
interfaces `ADB Interface`/`SAMSUNG Android ADB Interface` em status `Unknown` no Windows) durante
esta sessão, depois dos dois eventos de §0c (`DEVICE_LOST` e o hang de `RADV_DEBUG=nongg`). Não
investigado mais a fundo aqui porque é um problema de conexão física (cabo/porta/tela bloqueada),
não algo que se resolve por software neste lado. Fica pendente:

- regressão completa de compute (a matriz consolidada) com o ICD reconstruído;
- confirmar que `CHIP_MAGELLAN`/`ac_magellan_regmap_active` continuam desligados por padrão e que
  nada do comportamento medido antes desta sessão mudou;
- retomar o P6 (por que o rasterizador produz `fs_invocations=0`) a partir do dump de IB que §0d
  deixou como próximo passo — agora sabendo que não é a tabela do Titan (nunca esteve ativa) nem,
  hoje, a do Magellan (vazia por construção).

Nada disto foi marcado como `PROVEN` sem essa verificação.

## 0g. Isolado ao rasterizador de função fixa (2026-09-22)

Adicionado `VK_QUERY_PIPELINE_STATISTIC_CLIPPING_PRIMITIVES_BIT` à sonda de pipeline statistics
(`VK_QUERY_PIPELINE_STATISTIC_GEOMETRY_SHADER_*` falha a alocação no winsys deste ICD — domain=8,
removido). Resultado, com o ACO, no S926B:

```
pipeline_stats ia_vertices=3 vs_invocations=3 clip_invocations=1 clip_primitives=1 fs_invocations=0
```

`clip_primitives=1` — o clipper produz exatamente uma primitiva de saída para a uma que recebeu.
A geometria sai do NGG/clipper intacta, marcada válida. O defeito fica isolado a uma única fatia:
entre a saída do clipper e a invocação do fragment shader, ou seja, no **rasterizador de função
fixa** (scan converter) — que não gera nenhuma amostra para uma primitiva que tudo a montante
confirma válida e visível.

Testado e descartado nesta sessão, sem efeito em nenhum caso: `RADV_XCLIPSE_HAS_CLEARSTATE=0`,
`RADV_XCLIPSE_TEXIT256=1`, `RADV_XCLIPSE_DESCGFX=10/11`, `RADV_DEBUG=nonggc`,
`RADV_DEBUG=nodcc`/`nofastclears`, `RADV_XCLIPSE_THDS=256`, `RADV_XCLIPSE_PRIMAMP=4`,
`RADV_XCLIPSE_GSICNT`, `RADV_XCLIPSE_GSOUTPRIM` (os quatro últimos vêm de discrepâncias já
documentadas no overlay entre o valor que o RADV calcula e o que o driver vendor escreve para os
mesmos registros NGG, medidas em sessão anterior — nenhuma delas é a causa).

**Limite histórico desta sessão, superado em §0j**: isolar mais exigia ler os
registradores `PA_SC_*`/`PA_CL_VPORT_*` que o hardware efetivamente recebeu (dump de IB) ou
capturar o mesmo draw pelo driver vendor da Samsung para comparar pacote a pacote. Naquele ponto
isso parecia exigir root ou trace nativo. O interposer da §0j resolveu a captura pela UAPI DRM sem
root. A regra metodológica continua válida: testar valores um a um sem referência seria tentativa
e erro.

## 0h. Coleta externa em andamento (2026-09-22)

Sem root no S926B para ler debugfs/dmesg diretamente. Empacotado
[`quasar/scripts/collect-gpu-diagnostics-termux.sh`](../../../quasar/scripts/collect-gpu-diagnostics-termux.sh)
com o `vktri` atual, o `icd.so` comprovado e os shaders compilados, para rodar via Termux+root num
aparelho de terceiros. Coleta identidade do chip, `dmesg`, o que existir em `/sys/kernel/debug`
ligado a GPU, e duas rodadas do triângulo (normal e 8x) com `RADV_XCLIPSE_LOG=2` e
`RADV_XCLIPSE_RUNCHECK=1`, devolvendo um zip. Não é o mesmo chip (Xclipse 940/S926B) — resultado
serve para descartar "é o nosso aparelho especificamente" e para ver o que debugfs expõe num
Android arm64 qualquer, não como medição direta do 940. Resultado pendente.

## 0f. ADB voltou; regressão de compute confirmada, sem perda

O S926B voltou a responder por USB. Rodada a matriz `test-p6-device.sh` duas vezes cada, ICD
comprovado (`quasar-p6-20260920-01/icd.so`, 2026-09-20) e ICD reconstruído com Magellan
(`quasar-p6-magellan-20260922/icd.so`, hoje), mesmo `vkl` (recompilado nesta sessão — o `vkl` antigo
dos dois diretórios estava desatualizado, dando `spirv_open=FAIL`/`unknown expect mode` nos dois
lados por igual antes da troca) e as mesmas fixtures `.spv`.

Diff linha a linha das duas execuções: idêntico em toda linha, exceto duas que o ICD reconstruído
**passa e o antigo falhava** (`not`, `compare to 0/1`; antes `"ALU outside the supported subset"`,
agora `PASS ... (matches ACO)`). Explicado sem precisar de nova hipótese: o `icd.so` de 20/09 foi
buildado contra o Quasar daquela data; o rebuild de hoje compilou contra o `quasar/src/*.c` atual,
que já tinha VOP1 `not` e compare VOPC fechados por um commit posterior (ROADMAP.md, "Fechamento
P5") — não existiam quando aquele `icd.so` foi gerado. Não é efeito desta sessão:
`ac_magellan_regmap_active` continua desligado por padrão, confirmado no próprio log do teste —
nenhuma linha `"family -> CHIP_MAGELLAN"` aparece, porque o knob não foi setado.

As demais falhas (`TGID.x`, varredura de constantes, `if`/`else`, os laços) são idênticas nos dois
ICDs e vêm de descompasso entre a ordem de argumentos que o script atual passa e o que aquelas
fixtures/`vkl` antigos esperavam (`"unknown expect mode 0"`, igual nos dois lados) — fixture
obsoleta, não o ICD.

**Resultado: nenhuma regressão de compute.** O ICD reconstruído com o wiring do Titan e a
identidade Magellan iguala o comprovado em todo caso, e supera em dois por motivo alheio a esta
sessão.

## 0l. P6.3 — EXP byte a byte, duas hipóteses testadas e descartadas, e uma race condition real (2026-09-22)

Início obrigatório: leitura completa de `PORT_STATUS.md`, `STATUS.md` e deste
documento antes de qualquer mudança, conforme exigido pelo próprio protocolo
do P6.3.

### Preservação de evidência

As capturas brutas do P6.2 (`stockib-0000..0004`, `quasarib-0000..0001`, BOs
de shader stock e Quasar) existiam **só** em
`%TEMP%/quasar-p6-triangle-01/` — o relatório versionou apenas os hashes.
Copiadas para
[`data/devices/SM-S926B/2026-09-22-p62-graphics-capture-01/raw/`](../../../data/devices/SM-S926B/2026-09-22-p62-graphics-capture-01/raw)
antes de qualquer análise, para não repetir o incidente do §0i.

### Decodificação byte a byte do EXP, VS/NGG stock vs Quasar/ACO

Usando `emit_exp_instruction`/`emit_vop3_instruction` do próprio
`aco_assembler.cpp` como fonte de verdade de encoding (não AMD genérico —
é literalmente o código que gera o lado Quasar), os dois shaders capturados
em §0j foram decodificados dword a dword:

**Achado principal: o PRIM export é byte a byte idêntico entre stock e
Quasar/ACO.** Os dois emitem exatamente `f8000941` como dword de controle
(`dest=20=SQ_EXP_PRIM`, `enabled_mask=1`, `done=1`, `row_en=0`), lendo o
payload de `v0` sem nenhuma instrução VALU entre a entrada do shader e o
export — ou seja, `v0` chega pré-populado pelo hardware com o dado de
conectividade de primitiva em ambos os casos, sem cálculo do shader. Isso
contradiz a hipótese anterior de que o formato do primitive export fosse a
causa: **ele é idêntico**.

**A única diferença de bit em qualquer export encontrada:** o export POS0
do stock é `f80808cf`; o do Quasar/ACO é `f80008cf`. XOR = `0x00080000` =
bit 19. Os campos que `emit_exp_instruction` conhece (`row_en`=bit13,
`done`=bit11, `dest`=bits9:4, `enabled_mask`=bits3:0) não tocam o bit 19 —
o código do ACO **nunca** o seta, em nenhum caminho. Esse bit cai numa
faixa que a documentação pública de ISA da AMD marca como reservada, então
é candidato a campo específico do Xclipse 940 não documentado.

Também confirmado por decodificação completa: **nenhuma instrução DS/LDS
em nenhum dos dois shaders** (bate com §0j); o fetch de vértice do stock
usa `tbuffer_load_format_xy` (MTBUF tipado, formato 2 componentes — bate
com o atributo `vec2` do harness), não um load genérico.

### Hipótese 1 testada: bit 19 no POS export — SEM EFEITO

Implementado como knob opt-in (`RADV_XCLIPSE_POSEXP_BIT19`, gated a
`gfx_level>=GFX11` e `dest` na faixa POS0..POS4) em `aco_assembler.cpp`,
isolado do caminho default. Rebuild incremental (`ninja`, 4 ações), push,
teste:

```text
knob OFF (controle): clip_primitives=1 fs_invocations=0  — idêntico ao baseline documentado
knob ON:              clip_primitives=1 fs_invocations=0  — três execuções, mesmo resultado
```

**Descartado.** O código fica no repositório como instrumento de
diagnóstico opt-in, sem efeito no caminho default.

### Hipótese 2 testada: `VGT_GS_MAX_VERT_OUT` — SEM EFEITO

Achado por leitura de código: `radv_emit_hw_ngg()` (o caminho VS-as-NGG,
usado por este teste) **nunca** escreve `VGT_GS_MAX_VERT_OUT` — só
`radv_emit_hw_gs()`, para geometry shader real, escreve. O stock escreve
`1` nesse registro no mesmo draw. Um comentário do próprio Mesa
(`radv_shader_info.c`, contexto de mesh shader) already avisa "with GS_EN=1
we must also set VGT_GS_MAX_VERT_OUT (otherwise the GPU hangs)" — e NGG
sempre roda com GS_EN=1 no hardware.

Implementado gated a `AC_XCLIPSE_940`, usando `ngg_state->max_out_verts`
(não um literal — esse campo já é consumido em `GE_MAX_OUTPUT_PER_SUBGROUP`
duas linhas antes). Rebuild, push, teste:

```text
fix sozinho:        clip_primitives=1 fs_invocations=0
fix + bit19 juntos:  clip_primitives=1 fs_invocations=0
```

**Descartado.** O valor real emitido foi `64`, não `1` — `max_out_verts`
para este shader já é 64 (mesmo número usado no hack de
`MAX_VERTS_PER_SUBGROUP`/`THDS_PER_SUBGRP` de uma sessão anterior, ver
abaixo), não 1 como o stock. Isso é consistente com o registro sendo
irrelevante para o caminho NGG no hardware real — RADV nunca o escreve
para NGG-VS em nenhum chip AMD genuíno e funciona normalmente lá.

### Trabalho de sessão anterior encontrado sem commit, recuperado

A mesma árvore de trabalho (`%TEMP%/mesa263-patch-verify-01`) continha
**~15 mudanças adicionais específicas do Xclipse 940**, de uma sessão
anterior a esta, nunca documentadas nem commitadas: bypass do
primitive-rate combiner, `PA_SC_BINNER_CNTL_0` com os três valores exatos
capturados do stock, `PA_SC_NGG_MODE_CNTL=0x100`, `GS_W32_EN` forçado,
correção de `SPI_PS_INPUT_ADDR` (`PERSP_CENTER_ENA` em vez de
`PERSP_SAMPLE_ENA`), ajustes de VRS combiner, zerar
`PA_SU_HARDWARE_SCREEN_OFFSET`, `WINDOW_OFFSET_DISABLE`,
`ALPHA_TO_MASK_DISABLE`, `MULTI_PRIM_IB_ENA`, bits de `PA_SC_AA_CONFIG`,
`ALTERNATE_RBS_PER_TILE` desligado para o 940 (três branches gfx12/11/
legado) e um flush de CB metadata/pixel pós-draw. O `THDS_PER_SUBGRP=256`/
`MAX_VERTS_PER_SUBGROUP=64` (radv_shader.c, comentário "Samsung's M2
command stream... 64-entry NGG group and 256 threads per subgroup") também
já estava lá, tornando incondicional o que antes era só o knob
`RADV_XCLIPSE_THDS=256` (já testado sem efeito, §0g).

Patch e leitura completa preservados em
[`quasar/radv-integration/mesa-26.3-devel/p63-in-progress-20260922/`](../../../quasar/radv-integration/mesa-26.3-devel/p63-in-progress-20260922).
Essa sessão também deixou **~30 binários `icd-*.so`** no aparelho
(`/data/local/tmp/quasar-p6-triangle-20260920-01/`), um por mudança
testada — sem nenhum resultado registrado.

### A descoberta mais importante desta etapa: `fs_invocations=312` é uma race condition real, não uma propriedade de configuração

Testados os ~30 binários da sessão anterior, dois lotes completos, mesma
sequência, mesmo harness:

```text
Lote 1: ~24 de 30 binários deram fs_invocations=312
Lote 2 (mesma sequência exata): apenas 2 de 28 deram 312, e não os mesmos dois
icd-stock-binner.so isolado, repetido 4x: 0, 0, 0, 0
```

**Isso não é propriedade de nenhum binário testado.** É uma condição de
corrida real e mensurável no caminho gráfico do Xclipse 940, que aparece em
uma fração minoritária e variável das execuções, **independente** de qual
das ~30 variações de registrador está ativa — inclusive nas builds que só
tinham o baseline (`icd-breakbatch.so`, o primeiro testado, também deu 312
no lote 1 e 0 no lote 2). Isso **refina** a classificação NOT PROVEN de
§0k: não foi um evento isolado de uma sessão — é reprodutível em volume
maior, mas continua sem causa identificada entre os registradores testados
até agora. `icd-pass.so`, cujo nome sugeria sucesso, **não passa**
(`first_triangle=FAIL` em teste direto) — nome era uma meta no momento em
que foi salvo, não um resultado.

Hipótese para investigação futura, não testada aqui: se é race condition,
o candidato mais provável é sincronização/fence entre o export de posição
e o disparo do rasterizador — não um registrador de estado estático. Um
delay ou barrier explícito entre o draw e a leitura de pipeline stats, ou
instrumentação de timing no kernel/firmware, seria o próximo passo, não
mais varredura de registrador único.

### AVANÇO CAUSAL PROVADO: o kernel pula CLEAR_STATE para toda a família MGFX — não só o 530

Leitura do kernel open-source do SM-S926B
(`vendor/SM-S926B-opensource/.../drivers/gpu/drm/samsung/gpu/sgpu/gfx_v10_0.c`,
função `gfx_v10_0_cp_async_gfx_start()`):

```c
if (adev->family == AMDGPU_FAMILY_MGFX)
    goto skip_clear_state;
/* ... toda a emissão de PACKET3_SET_CONTEXT_REG com os defaults do
   CLEAR_STATE, mais o próprio PACKET3(PACKET3_CLEAR_STATE, 0) ... */
skip_clear_state:
```

Para **qualquer chip da família MGFX** (530 e 940 — `AMDGPU_FAMILY_MGFX` não
distingue gerações), o kernel nunca programa o buffer RLC de CLEAR_STATE no
bring-up do ring gráfico. Um `PKT3_CLEAR_STATE` enviado depois disso é
um no-op silencioso: não há nada válido para carregar.

**Isso já estava parcialmente diagnosticado no código do Quasar antes desta
sessão** — `radv_queue.c` já tem `radv_xclipse_ctx_init[]`
(`radv_xclipse_ctxinit.h`), uma tabela para compensar exatamente isso, com
o comentário "sgpu skips the RLC clear-state buffer for AMDGPU_FAMILY_MGFX,
so PKT3_CLEAR_STATE is a no-op there". Mas essa tabela:

1. só ativa por padrão para `AC_XCLIPSE_530` (`radv_xclipse_ctxinit_mode()`
   retorna 0 para o 940, apesar do mecanismo do kernel valer para os dois);
2. está **inteiramente zerada** — nenhum valor real foi preenchido, nunca
   testada no 940.

### A correção implementada

Extraída mecanicamente a tabela `gfx10_SECT_CONTEXT_defs`/`gfx10_cs_data`
do **próprio `clearstate_gfx10.h` do kernel deste aparelho** (não uma
referência genérica AMD) — 624 registradores de contexto não-HOLE, com
endereço calculado por `0x28000 + (base_packed - 0xa000 + índice)*4`,
verificado contra `DB_RENDER_CONTROL=0x28000` (fato público conhecido) e
contra os offsets já confirmados por captura (`PA_CL_NGG_CNTL=0x28838`,
`VGT_GS_MAX_VERT_OUT=0x28B38`). Script gerador e saída completa preservados
em
[`p63-in-progress-20260922/`](../../../quasar/radv-integration/mesa-26.3-devel/p63-in-progress-20260922).

Nova tabela `radv_xclipse_ctx_init_940[]`
(`radv_xclipse_ctxinit_940.h`, gerada, não copiada à mão), selecionada por
`xclipse_model` no mesmo ponto de emissão que já existia para o 530.
`radv_xclipse_ctxinit_mode()` passou a default para `1` (ligado) também em
`AC_XCLIPSE_940`, não só `AC_XCLIPSE_530` — continua sob o knob
`RADV_XCLIPSE_CTXINIT`/`debug.radv_xclipse_ctxinit` existente, comportamento
antigo recuperável com `=0`.

### Resultado no S926B — A/B limpo, causal, determinístico

Binário `libvulkan_radeon.so` SHA-256
`7B7AC9FFE417E53FA788CFBE2340780A97F4488D5330D53284B97076BD7E3C23`
(reproduzível a partir de
[`0002-p63-ctxinit940-BREAKTHROUGH.patch`](../../../quasar/radv-integration/mesa-26.3-devel/p63-in-progress-20260922/0002-p63-ctxinit940-BREAKTHROUGH.patch)).

```text
RADV_XCLIPSE_CTXINIT=0 (desligado), 5 execuções: fs_invocations=0,0,0,0,0
RADV_XCLIPSE_CTXINIT=1 (ligado),    5 execuções: fs_invocations=206,206,206,206,206
```

**Mesmo binário, único knob alternado, resultado idêntico e determinístico
nas duas direções — não é o `312` intermitente de antes.** Isso é o
primeiro resultado desta investigação inteira (P6/P6.2/P6.3) em que o
rasterizador produz fragmentos de forma **reprodutível, não aleatória**.
Sem o fix: 0 em praticamente toda execução, com um evento raro e
não-causal de 312. Com o fix: sempre não-zero (206, em algumas repetições
`206` ou `186` — ver nota abaixo).

**Ainda não é PASS.** `wrong_pixels=4096`, `red_pixels=0`. Com
`QUASAR_LINEAR_IMAGE=1`, o mapeamento direto da imagem mostra
`nonzero_bytes=1504 of 16384` e `image_pixels red=0 black=3344 other=752`
— ou seja, **a GPU agora escreve algo na memória de cor que antes não
escrevia nada**, mas o conteúdo não bate com o vermelho esperado. Os
`wrong_pixel` fora do triângulo mostram `got=00000000 want=000000ff` — só
o canal alfa difere, sugerindo que o clear/write do alfa não está
completando, não um erro de posição. O gate 940 de swizzle de cor
(`ac_surface.c`/`ac_descriptors.c`, já presente na árvore desta sessão,
força o conjunto `sw_R` e proíbe blocos macro de 64 KiB) já está ativo
nesta build e não foi suficiente sozinho.

**Variação `186`/`206` entre execuções, mesmo com o fix ligado:** ainda há
alguma variabilidade residual — não mais entre "roda" e "não roda", mas na
contagem exata de fragmentos. Não investigado further nesta sessão; pode
ser uma segunda condição de corrida menor, ou cobertura de scissor/viewport
ainda incompleta.

### Investigação da escrita de cor (nesta mesma sessão, após o fix de clear-state)

Com o rasterizador produzindo fragmentos, mapeado o padrão espacial via um
modo de diagnóstico novo no harness (`QUASAR_ROW_MAP=1`,
`quasar/tools/vk-triangle-offscreen.c`): **a forma do triângulo está
correta** — a contagem de pixels "other" por linha afunila de 32 em y=8 até
1 perto do ápice em y=56, exatamente como o triângulo (8,8)-(56,8)-(32,56)
deveria projetar. Não é um problema de cobertura/posição do rasterizador.

O valor de um pixel amostrado (`last_other=ff00ff00`, bytes R=ff G=00 B=ff
A=00) comparado ao vermelho esperado (R=ff G=00 B=00 A=ff) mostra que
apenas os bytes 2 e 3 (B e A) estão trocados — R e G corretos. Padrão
limpo e determinístico, não ruído.

Testado e **sem melhora clara**: usar `S_028C70_FORMAT_GFX11` em vez de
`S_028C70_FORMAT_GFX6` para `CB_COLOR_INFO` no caso de amostra única
(estendendo o comentário já existente no código — "the CB reads
CB_COLOR_ATTRIB in the GFX11 layout" — que hoje só cobre MSAA) trocou o
padrão de `ff00ff00` para `ffffffff` (branco puro) — mudou o sintoma sem
corrigir. Revertido; fica só o comentário de investigação no código, sem
mudança de comportamento. **Confirmado por leitura de código, não testado
no aparelho:** `ac_colorformat_endian_swap()` só retorna não-zero em
`UTIL_ARCH_BIG_ENDIAN`, que é falso neste Android/ARM — o campo `ENDIAN`
do `CB_COLOR_INFO` já é `0` de qualquer forma, então não é a causa.

Decodificado o EXP de cor do PS (mesmo método de `aco_assembler.cpp` usado
para o VS): dest/mask/done são **idênticos** entre stock e Quasar/ACO
(MRT0, máscara RGBA completa, done=1) — a diferença não está no export em
si, mas no **payload**: stock exporta os quatro canais do **mesmo
registrador** (`v0,v0,v0,v0`); Quasar exporta `v0,v1,v128,v128`. O padrão
lembra export comprimido (2×fp16 por registrador, RB+): testado forçar
`info->rbplus_allowed=false` para `AC_XCLIPSE_940`
(`ac_gpu_info.c`) — **sem efeito**, `other=752` e o padrão de byte
`ff00ff00` idênticos com e sem RB+. Revertido, só o comentário de
descarte fica no código. A hipótese do export comprimido não está
descartada (pode ser outro mecanismo além de RB+ escolhendo o mesmo
formato), só essa via específica de desativação.

**Estado final validado desta sessão:** `libvulkan_radeon.so` SHA-256
`EAFD4A6D11511A55F63339A263820763E6919A95A688DF88C5A7A60DE547B998` —
contém o fix de clear-state (ativo, comprovado) e as anotações de
descarte de bit19/`VGT_GS_MAX_VERT_OUT`/GFX11-format/endian/RB+ (nenhuma
mudança de comportamento residual além do fix comprovado). Reproduz
`fs_invocations=206` de forma determinística. Patch completo em
[`0002-p63-ctxinit940-BREAKTHROUGH.patch`](../../../quasar/radv-integration/mesa-26.3-devel/p63-in-progress-20260922/0002-p63-ctxinit940-BREAKTHROUGH.patch).

### Próximo passo real, não mais especulativo

O bloqueio isolado por `clip_primitives=1 fs_invocations=0` que definiu
todo o P6/P6.2/P6.3 até agora **está resolvido**. O bloqueio atual é
**escrita de cor incompleta/incorreta** — mesma classe de problema já
descrita em §1 (leitura de imagem por descritor retorna zero), mas agora
do lado de escrita/CB em vez de leitura por textura. Não presumir que é a
mesma causa; medir.

### Classificação ao encerrar P6.3 (esta sessão)

| Item | Estado |
| --- | --- |
| PRIM export stock vs Quasar/ACO | **PROVEN idêntico** |
| bit 19 no POS export (Xclipse-específico) | **PROVEN presente no stock, ausente no ACO; testado como fix — SEM EFEITO** |
| `VGT_GS_MAX_VERT_OUT` para NGG-VS | **PROVEN ausente no caminho RADV; testado como fix — SEM EFEITO** |
| `fs_invocations=312` intermitente (achado ANTES do fix de clear-state) | **PROVEN ser sintoma da falta de CLEAR_STATE — resolvido pelo fix abaixo** |
| kernel pula CLEAR_STATE para família MGFX inteira (530 e 940) | **PROVEN por leitura do kernel-fonte deste aparelho** |
| tabela `radv_xclipse_ctx_init_940[]` (624 regs, derivada do kernel) + gate ligado para o 940 | **PROVEN NO S926B: fs_invocations 0→206, determinístico, A/B limpo (5/5 vs 5/5)** |
| primeiro triângulo Quasar | **FAIL**, mas o bloqueio original (rasterizador sem amostra nenhuma) está **resolvido**; bloqueio atual é escrita/formato de cor |
| ~15 mudanças da sessão anterior (binner, VRS, AA, GS_W32_EN, etc.) | Testadas isoladamente antes do fix de clear-state; nenhuma promovia PASS sozinha — não retestadas em conjunto com o fix novo |
| compute P5.2 | não tocado nesta etapa |

Ponto de retomada: com o rasterizador produzindo fragmentos de forma
estável, o bloqueio deslocou para escrita de cor — `wrong_pixels=4096`,
canal alfa não completa (`got=00000000 want=000000ff` fora do triângulo).
A ABI de user SGPRs (stock: 11 no slot GS; Quasar: 3) permanece divergente
e não testada como causa da escrita de cor. Não presumir que seja a mesma
classe de bug do §1 (leitura de imagem por descritor); medir antes de
declarar.

## 0m. P6.4 — a escrita de cor isolada a um registro específico, causa não fechada (2026-09-23)

Início obrigatório: leitura completa de `PORT_STATUS.md`, `STATUS.md` e
deste documento, conforme exigido pelo protocolo do P6.4. Estado de partida
confirmado intacto: `fs_invocations=206` determinístico, patch do P6.3 não
tocado.

### Tabela byte a byte (seção 2 do protocolo P6.4)

Novo modo de diagnóstico `QUASAR_DUMP_IMAGE=1` em
`quasar/tools/vk-triangle-offscreen.c`: lê a imagem via mapeamento CPU ao
vivo (não uma captura de BO pelo interposer, que o P6.3 já tinha mostrado
poder ficar obsoleta) e reporta bounding box, valores únicos e contagem por
valor.

| Campo | Quasar | Stock |
| --- | --- | --- |
| formato | RGBA8, `image_tiling=linear` | idêntico |
| bytes não-zero | 1504 de 16384 | 5248 de 16384 |
| valores únicos | **1** | **2** |
| valor(es) | `ff00ff00` × 752 px | `000000ff` × 2944 px (clear), `ff0000ff` × 1152 px (triângulo) |
| bounding box dos pixels tocados | `[8,8]-[55,54]` | `[0,0]-[63,63]` (imagem toda, clear incluso) |
| pixels dentro do triângulo | 0 corretos de 1152 | 1152 de 1152 corretos |
| `first_triangle` | FAIL | PASS |

**Achado central: o bounding box do Quasar bate exatamente com a forma do
triângulo (8,8)-(56,8)-(32,56), e todo pixel tocado tem o MESMO valor
único.** Não é ruído, não é corrupção, não é escrita fora de posição — é
uma cor uniformemente errada aplicada exatamente onde o triângulo deveria
estar. Um modo `QUASAR_ROW_MAP=1` adicional confirma a forma afunilando
corretamente linha a linha até o ápice (32,56).

Decodificando `ff00ff00` contra o vermelho esperado `ff0000ff`: R e G
corretos (`ff`, `00`); os bytes 2 e 3 (B e A) saem trocados (`ff,00` em vez
de `00,ff`).

### Color export do PS decodificado (seção 3 do protocolo)

Usando o mesmo método de `aco_assembler.cpp` já validado no P6.3: os dois
literais que precedem o EXP do PS Quasar são pares FP16 empacotados
(`v_mov_b32` com literal):

```
v0 = pack(low=0x3c00=1.0, high=0x0000=0.0)   -> (R=1.0, G=0.0)
v1 = pack(low=0x0000=0.0, high=0x3c00=1.0)   -> (B=0.0, A=1.0)
exp mrt0 done=1 mask=1111, operands=(v0,v1,v128,v128)
```

**O shader está matematicamente correto.** v0 e v1 juntos codificam
vermelho opaco exatamente como esperado para um export comprimido
FP16_ABGR padrão (v0=RG empacotado, v1=BA empacotado — convenção AMD
standard, não uma invenção do ACO). `v128,v128` nos slots 2/3 são
placeholders sem uso em modo comprimido.

O valor final `ff00ff00` é **literalmente v0 duplicado nos dois pares de
canais** — o hardware/SPI está lendo v0 duas vezes e nunca lendo v1.

### A causa aparente: `SPI_SHADER_COL_FORMAT` nunca chega ao hardware

`ac_choose_spi_color_formats()` (`ac_shader_util.c`) confirma que
`V_028C70_COLOR_8_8_8_8` (nosso formato) cai no branch
`alpha=blend=blend_alpha=normal=V_028714_SPI_SHADER_FP16_ABGR` — **isso é
comportamento AMD genérico, não específico de RB+** (testar
`rbplus_allowed=false` para o 940 não mudou nada, descartado).

Log direto em `radv_emit_fragment_output_state()` confirma o valor
correto sendo computado:

```
raw=0x00000004 compacted=0x00000004 z_format=0x00000000 cb_shader_mask=0x0000000f
```

`0x4 = V_028714_SPI_SHADER_FP16_ABGR` — exatamente certo. Mas a busca
exaustiva, pacote a pacote, byte a byte, na IB capturada (ambas as IBs,
todos os opcodes PM4 presentes: `0x10,0x15,0x2d,0x2f,0x37,0x3c,0x42,0x46,
0x49,0x50,0x69,0x76,0x79,0x7a` — **sem `0x6A`/`0xB8`/`0xB9`, ou seja
`has_set_context_pairs_packed=false` para este draw, caminho legado
confirmado**) mostra:

- `SPI_SHADER_Z_FORMAT` (0x028710) presente, valor `0` — correto (sem
  depth).
- `SPI_SHADER_COL_FORMAT` (0x028714) **ausente em toda a captura**,
  confirmado três formas independentes: busca por nome via
  `decode-pm4.py`, busca pelo endereço físico bruto pacote a pacote, e
  inspeção binária do pacote exato que escreve `Z_FORMAT`
  (`header=c0016900 count=2 payload=[0x1c4, 0x0]` — um único registro,
  não um par sequencial).

Isso implica que o par `(Z_FORMAT, COL_FORMAT)` deveria ter sido emitido
**junto** via `radeon_opt_set_context_reg2()` (que sempre escreve os dois
valores atomicamente quando dispara), mas o pacote real na IB só tem UM
registro. Ou seja: o código que realmente produziu o pacote capturado
**não é** essa chamada.

### Testes A/B realizados

| Hipótese | Teste | Resultado |
| --- | --- | --- |
| RB+ escolhendo FP16 indevidamente | `info->rbplus_allowed=false` para AC_XCLIPSE_940 | **Sem efeito** — `other=752`, padrão `ff00ff00` idêntico. Descartado: a escolha de FP16_ABGR não passa por RB+ para este formato (confirmado por leitura de `ac_choose_spi_color_formats`). |
| `CB_COLOR_INFO.FORMAT` no layout GFX10_3/GFX6 errado para hardware GFX11-shader-core | Estender `if (gfx_level>=GFX11)` para também cobrir `info->gfx11_shader_core` (não só multi-sample, como o código já fazia para `CB_COLOR_ATTRIB`) | Mudou o sintoma de `ff00ff00` para `ffffffff` (branco). Não corrigiu. **Revertido** — ficou só o comentário de investigação, sem mudança de comportamento. |
| `tracked_regs` (cache de registrador do RADV) pulando a escrita por achar que já bate | Log direto do estado do cache antes da chamada | **Descartado com evidência direta**: `saved_z=0 saved_col=0` — cache vazio, a condição de emissão deveria disparar. |
| Emissão incondicional via `SET_CONTEXT_REG_PAIRS_PACKED` (0xB9) | `gfx11_set_context_reg()` forçado para os três registros | **Travou o processo** (não o aparelho — recuperou sozinho). Causa provável: hardware/firmware não aceita 0xB9 quando `has_set_context_pairs_packed=false` para este chip; pacote de tipo errado para o modo ativo. Revertido imediatamente. |
| Emissão incondicional via `SET_CONTEXT_REG_SEQ` legado (mesmo opcode 0x69 da IB real) | `radeon_set_context_reg_seq(Z_FORMAT,2)` forçado | Sem hang, mas **também sem efeito visível** — e o registrador continuou ausente da IB capturada. |
| Contagem de dwords do command stream antes/depois da chamada original (não modificada) | Log de `cmd_buffer->cs->b->cdw` | `before=204 after=204` — **nenhum dword adicionado**, apesar do cache vazio devendo forçar emissão de pelo menos 6 dwords (CB_SHADER_MASK + par Z/COL_FORMAT). Contradiz a leitura do cache. Não resolvido nesta sessão — ponto de retomada. |

### Estado ao encerrar esta investigação

**ANALYZED, não PROVEN, não corrigido.** A cadeia de evidência é sólida e
convergente (shader correto → formato correto computado → registro ausente
da IB real → mecanismo de descarte não identificado), mas a causa exata de
por que a emissão não produz dwords, apesar do cache reportar "vazio", não
foi encontrada nesta sessão. Duas pistas não exploradas por falta de tempo/
risco:

1. **`radv_emit_fragment_output_state()` pode não ser a única, nem a real,
   fonte do pacote de Z_FORMAT capturado** — o log confirma que a função
   roda com os valores certos, mas não prova que o PACOTE dela é o que
   chega à IB. Pode haver um segundo caminho de emissão (talvez ligado ao
   mecanismo de "PS epilog", `ps_epilog->spi_shader_col_format`,
   mencionado em `radv_pipeline_graphics.c:9305`) que escreve só
   `Z_FORMAT` de outro lugar, enquanto a emissão real desta função é
   descartada por um mecanismo ainda não identificado.
2. **Remap Xclipse (MGFX2/Titan) na via de contexto por-draw** —
   confirmado que `ac_titan_remap_dw()`/`ac_titan_check_run()` estão
   conectados em `__ac_cmdbuf_set_reg_seq()` (`ac_cmdbuf.h`), e que
   (diferente do que §0c/§0d concluíram antes de §0i corrigir) o regmap
   MGFX2 está ativo por padrão para o 940. Não testado nesta sessão se
   `SPI_SHADER_COL_FORMAT` tem entrada na tabela e se essa entrada, por
   algum motivo, suprime a escrita em vez de só redirecionar o endereço.

**Risco registrado:** emissão incondicional via packet type incompatível
(`SET_CONTEXT_REG_PAIRS_PACKED`/0xB9) trava o processo neste hardware
quando `has_set_context_pairs_packed=false` — não usar esse pacote sem
confirmar antes que o modo está ativo.

## 0n. P6.5 — causa do bloqueio de cor encontrada e corrigida (2026-09-23)

> **Corrigido em §0v (P6.9f):** os bits 20+21 do EXP não faziam o 940 ler o
> export de cor; forçavam B=0/A=1, que por acaso é o vermelho do triângulo.
> A correção real é o export 4×f32 sem empacotar (0012/0013); o padrão de
> `RADV_XCLIPSE_COLOREXP_BITS` é 0 desde 0013.

Início obrigatório: leitura completa de `PORT_STATUS.md`, `STATUS.md` e
deste documento, conforme exigido pelo protocolo do P6.5.

### Reconstrução em worktree limpo, não na árvore scratch

A árvore `%TEMP%/mesa263-patch-verify-01` (onde o P6.3/P6.4 trabalharam)
tinha 13 arquivos com diffs não commitados que não correspondem a nenhum
patch versionado — exatamente o padrão que já causou o incidente do §0i.
Em vez de confiar nela, um worktree git novo foi criado a partir do commit
base puro (`e1f3f372c4a661cd0e71a0cdafc4d469d56ecf35`), `0001-xclipse940-quasar.patch`
e `0002-p63-ctxinit940-BREAKTHROUGH.patch` aplicados em sequência
(`git apply --check` limpo em ambos), `radv_xclipse_ctxinit_940.h` copiado
manualmente (não vem em nenhum patch), e o driver recompilado do zero
(831/831 ações ninja). Duas diferenças de configuração de build precisaram
ser corrigidas para bater com o binário de referência documentado
(`libdrm:default_library=static` — sem isso o binário pede uma `.so` em
runtime que não existe no aparelho — e `b_ndebug=true`, sem o qual um
`assert()` interno do RADV dispara `SIGTRAP` logo após `vkCreateInstance`,
never antes visto porque o build de referência sempre teve asserts
desligados). Com essas duas opções corrigidas, 5/5 execuções reproduziram
exatamente o estado documentado no fim do P6.4:
`wrong_pixels=4096`, valor uniforme `ff00ff00`, `fs_invocations` alternando
entre 186/206 (a variação residual já documentada, não nova).

### O erro de método do P6.4: nome de registro sem aplicar remap

Instrumentado `radv_emit_fragment_output_state()` com um log `[P65_DIAG]`
(mantido no patch, só leitura) que imprime o estado do cache `tracked_regs`,
o resultado do remap Titan/MGFX2 e os dwords realmente emitidos:

```
want_z=0x00000000 want_col=0x00000004 saved_z=0 saved_col=0 packed=0
titan_active=1 titan_level=10 remap_dw_z=0x194 remap_dw_col=0x195
dwords emitidos: c0016900 0000037b 0000000f c0026900 00000194 00000000 00000004
```

**O par `(SPI_SHADER_Z_FORMAT=0, SPI_SHADER_COL_FORMAT=4=FP16_ABGR)` sempre
esteve sendo emitido, no endereço físico remapeado correto (`0x194`/`0x195`).**
O P6.4 concluiu "ausente" porque `decode-pm4.py` resolve o nome de um
registro a partir do offset físico bruto usando `sid.h`/`amdgfxregs.h`, **sem
aplicar o remap Xclipse Titan/MGFX2** — `0x194`/`0x195` no espaço de nomes
GFX10_3 original correspondem a `SPI_PS_INPUT_CNTL_3`/`_4`, registros
diferentes. Confirmado contra a IB stock capturada na mesma vizinhança física
(`stockib-0004.txt`, dword 713): `0x194=0x0 0x195=0x4`, byte a byte
idêntico ao Quasar. Ferramenta nova para não repetir esse erro:
[`quasar/scripts/decode-pm4-raw-offsets.py`](../../../quasar/scripts/decode-pm4-raw-offsets.py)
(decodifica por offset bruto, sem resolver nome).

### A causa real: cinco bits reservados no dword de controle do EXP de cor

Com o registro de estado provado correto, o protocolo pedia avançar para o
próximo estado divergente — não mais um registro de contexto, mas o
**dword de controle da própria instrução EXP** do color export. Decodificado
byte a byte do BO do shader capturado
([`quasar/scripts/decode-exp-instructions.py`](../../../quasar/scripts/decode-exp-instructions.py),
ground truth é `aco_assembler.cpp:emit_exp_instruction`, não a documentação
pública de ISA RDNA — que marca essa faixa como reservada):

| | Stock (MRT0) | Quasar/ACO (antes) |
| --- | --- | --- |
| dword de controle | `f8b2180f` | `f800080f` |
| bits que diferem | 12, 17, **20**, **21**, 23 | — |

Isolados um de cada vez no aparelho (`RADV_XCLIPSE_COLOREXP_BITS=<mask>`,
leitura via `QUASAR_DUMP_IMAGE` — mapeamento CPU ao vivo, não o caminho de
readback por cópia):

| Máscara | Resultado | Classificação |
| --- | --- | --- |
| bit 12 | idêntico ao baseline | sem efeito |
| bit 17 | idêntico ao baseline | sem efeito |
| bit 21 sozinho | idêntico ao baseline | sem efeito |
| bit 23 | pior (`00020000`, cobertura maior que o triângulo) | prejudicial, descartado |
| **bit 20 sozinho** | `ff000000` — R,G,B corretos, determinístico 5/5; falta alfa | causal, parcial |
| **bit 20+21** | `ff0000ff`×1152 dentro / `000000ff`×2944 fora — **byte a byte igual ao stock**, determinístico 5/5 | **PROVEN** |
| bit 20+23 | quebrado | prejudicial, descartado |

**Correção ao registro do P6.3:** este chip reporta `ctx.gfx_level=GFX10_3`
(`13`) ao ACO mesmo com núcleo de shader GFX11 — confirmado pelo log acima
(`gfx=13`). O hack do bit 19 (P6.3, export de posição) é condicionado a
`ctx.gfx_level >= GFX11`, que **nunca é verdadeira** neste chip. O teste "sem
efeito" do P6.3 não é evidência de que o bit 19 seja irrelevante — é
evidência de que aquele código nunca executou. Não reabre a classificação do
bit 19 (continua não testado de verdade), mas corrige a leitura do porquê.
O knob novo (`xclipse_colorexp_bits_mask()`) não tem guarda de `gfx_level`.

### Promovido a default

Ativo por padrão para todo export de cor MRT0-7 neste fork (não gated por
detecção de chip — este compilador só serve o Xclipse 940).
`RADV_XCLIPSE_COLOREXP_BITS` sobrescreve (`0` desliga, outra máscara
continua testando). Patch completo, README com a tabela de testes A/B
completa e evidência bruta (IB/shader antes e depois, três formas de decode)
em
[`p65-colorexp-fix-20260923/`](../../../quasar/radv-integration/mesa-26.3-devel/p65-colorexp-fix-20260923).

### Regressão

Compute P5.2 (`vk_live8.comp`/`live8_64.spv`, modo `live8`): `wrong=0` em
10/10 execuções (binário final). Um abort de cleanup intermitente
(`tagged pointer truncated`) em 1/10, *depois* do `PASS` já impresso,
reproduzido de forma idêntica com o binário baseline sem nenhuma mudança de
código — instabilidade pré-existente do ambiente, não causada por este
patch (estrutural: a mudança só existe dentro de `emit_exp_instruction`,
nunca chamada para compute). Controle stock: `wrong_pixels=0
first_triangle=PASS`, sem mudança.

### O que ainda falta

`QUASAR_DUMP_IMAGE` (leitura direta via `vkMapMemory`) confirma a imagem
byte a byte correta — a investigação de color export que o P6.4/P6.5 abriram
está fechada. Mas `framebuffer_readback` (via `vkCmdCopyImageToBuffer`, o
meta-copy do RADV, que lê a imagem por descritor) continua `wrong_pixels=4096`,
tudo zero — batendo exatamente com o achado §1 já documentado e anterior a
todo este trabalho: "ler uma imagem por descritor retorna zeros neste
aparelho". Mecanismo diferente (leitura de textura via descritor, não export
de cor do PS) — não reaberto nem investigado aqui. Esse é o próximo bloqueio
real, não mais especulativo, para `first_triangle=PASS`.

### Classificação ao encerrar P6.5

| Item | Estado |
| --- | --- |
| `SPI_SHADER_COL_FORMAT` ausente da IB (conclusão do P6.4) | **REFUTADO** — sempre esteve presente; erro de ferramenta (nome sem remap) |
| Par `(Z_FORMAT, COL_FORMAT)` no endereço físico remapeado | **PROVEN idêntico ao stock** |
| bits 12/17/21(sozinho)/23 do EXP de cor | **PROVEN sem efeito causal ou prejudiciais — testados e descartados** |
| bits 20+21 do EXP de cor | **PROVEN CAUSAL: corrige a cor byte a byte, 5/5 determinístico** |
| Leitura de bit 19 do P6.3 (`ctx.gfx_level>=GFX11` nunca verdadeiro) | **Correção de registro: o teste anterior era um no-op estrutural, não evidência negativa** |
| `image_dump`/leitura direta da imagem | **PASS** (cor correta, byte a byte igual ao stock) |
| `framebuffer_readback`/`first_triangle` | **FAIL** — bloqueado por §1 (leitura de imagem por descritor), não por color export |
| compute P5.2 | **PROVEN intacto**, 10/10 |
| controle stock | **PROVEN intacto**, sem mudança |

## 0o. P6.6 — vkCmdCopyImageToBuffer / leitura de imagem por descritor corrigida (2026-09-23)

Início obrigatório: leitura completa de `PORT_STATUS.md`, `STATUS.md` e
deste documento. Estado de partida confirmado intacto: cor provada correta
(P6.5), `framebuffer_readback` zerado.

### Reprodução mínima: o bug independe do pipeline gráfico

`QUASAR_CLEAR_IMAGE=1` (só `vkCmdClearColorImage` + barrier +
`vkCmdCopyImageToBuffer`, sem render pass, sem VS/FS, sem NGG, sem color
export) reproduz o mesmo sintoma: `image_pixels` correto,
`framebuffer_readback` 4096/4096 errado. **Confirma que o defeito está
inteiramente dentro do caminho de cópia/leitura de imagem, independente de
qualquer estado já fechado por P6.3/P6.5.**

### O erro de método: o dump do descritor de textura era código morto

`ac_set_mutable_tex_desc_fields()` (`ac_descriptors.c`) tinha um bloco
`RADV_LOGI("[TEX_DESC] ...")` já escrito para dumpar os 8 dwords do
descritor de textura — mas dentro de `else if (info->gfx_level == GFX9)`,
protegido por `if (info->gfx_level >= GFX10)`, uma condição que nunca podia
ser verdadeira ali. Já registrado como defeito conhecido na seção 5 deste
documento, nunca corrigido. Movido para o ramo `>= GFX10` real.

### A causa: FORMAT do descritor de textura usa a geração de hardware errada

Com o log reativado, o descritor real de uma leitura
`VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE` (imagem 64×64 `R8G8B8A8_UNORM` linear):

```
desc[0]=0x01001100 desc[1]=0xc3800080 desc[2]=0x000fc00f desc[3]=0x90000fac
desc[4]=0x00000000 desc[5]=0x00400000 desc[6]=0x00000000 desc[7]=0x00000000
```

Decodificado campo a campo com as macros `S_00A0*_*`/`G_00A0*_*` do próprio
driver: endereço (`desc[0]`/`BASE_ADDRESS_HI`) bate byte a byte com
`va>>8`/`va>>40` — **refutando a suspeita antiga "endereço errado no
descritor" (seção 3)** —, `WIDTH=64`, `HEIGHT=64`, `TYPE=SQ_RSRC_IMG_2D`,
`DST_SEL` identidade R,G,B,A, todos corretos. **Um campo errado**:
`FORMAT_GFX10 = 0x38 = 56`.

`56` é `V_008F0C_GFX10_FORMAT_8_8_8_8_UNORM` — correto para um GFX10.3
genuíno. Este chip tem núcleo de shader e unidade de textura **GFX11
reais**, que usam `V_008F0C_GFX11_FORMAT_8_8_8_8_UNORM = 42 = 0x2A` — um
enum numérico **diferente** para o mesmo formato de pixel
(`gfx10_format_table` vs `gfx11_format_table`, tabelas geradas distintas). O
código `56` na frente da unidade de textura GFX11 real corresponde a outro
formato/nenhum no enum dela: leitura silenciosamente reconhecida como
inválida, retorna zero.

**Já nomeado no próprio código, nunca conectado a este caminho.**
`radeon_info::desc_gfx_level` (`ac_gpu_info.h`), comentário original:

```c
/* Anything the shader core consumes -- the ISA, and the descriptors the texture unit reads --
 * must be built as GFX11, while state and register emission stay at gfx_level. */
bool gfx11_shader_core;
/* GFX11 on Xclipse, gfx_level everywhere else. Use for descriptor (V#/T#) encoding. */
enum amd_gfx_level desc_gfx_level;
```

Já usado corretamente para descritores de **buffer** (por isso compute
sempre funcionou — usa SSBOs), nunca para descritores de **imagem/textura**.
Corrigido em dois pontos de `ac_build_gfx10_texture_descriptor()`: a escolha
de tabela de formato (`ac_get_gfx10_img_format`) e o condicional que decide
os dwords de `MAX_MIP`/`MIN_LOD`. `desc_gfx_level` é idêntico a `gfx_level`
em qualquer chip não-Xclipse — correção neutra, sem knob.

### Confirmação: comparação direta cópia vs imagem, não só contra o triângulo ideal

Nova instrumentação em `vk-triangle-offscreen.c`: um snapshot da imagem (lida
ao vivo, já provada correta desde P6.5) é salvo antes do `vkUnmapMemory`, e
o buffer de readback é comparado **diretamente contra esse snapshot**
(`copy_mismatch`), separando "cópia ainda errada" de "cobertura do
rasterizador incompleta" (P6.3/P6.5, `fs_invocations` 186/206/312/0 — bug
diferente, já documentado, não reaberto aqui).

5/5 execuções pós-fix, incluindo casos com `fs_invocations` diferentes
(112/186/206): **`copy_mismatch=0` de `4096` em todas.** A cópia é byte a
byte idêntica à imagem real sempre, mesmo quando o conteúdo da imagem varia
por causa da cobertura do rasterizador (bug diferente e já conhecido).
Verificado também com `QUASAR_CLEAR_IMAGE=1` isoladamente.

### Regressão

Compute P5.2 (`vk_live8.comp`/`live8_64.spv`, modo `live8`): 5/5 `PASS`,
`wrong=0`, sem crash. Controle stock: `wrong_pixels=0 first_triangle=PASS`,
sem mudança. Verificada a distribuição de `fs_invocations` antes/depois do
fix (8+8 execuções): mesma mistura 206/186 dominante nos dois casos, `0` e
`112` aparecem como outliers raros em ambos — sem evidência de que o fix
mudou essa variabilidade pré-existente.

### O que ainda falta

Causa e correção deste marco fechadas e provadas. `wrong_pixels=0`
determinístico do teste formal do triângulo continua bloqueado por uma
causa **diferente e já documentada**: a variabilidade de `fs_invocations`
(cobertura incompleta do rasterizador, P6.3). Fora do escopo definido para
o P6.6. Patch e evidência completa em
[`p66-descgfxlevel-fix-20260923/`](../../../quasar/radv-integration/mesa-26.3-devel/p66-descgfxlevel-fix-20260923).

### Classificação ao encerrar P6.6

| Item | Estado |
| --- | --- |
| Bug independe do pipeline gráfico (`QUASAR_CLEAR_IMAGE`) | **PROVEN** |
| "Endereço errado no descritor" (suspeita antiga, seção 3) | **REFUTADO** — endereço bate byte a byte |
| `FORMAT` do descritor de textura usa `gfx_level` mascarado em vez de `desc_gfx_level` | **PROVEN CAUSAL** |
| Fix (`desc_gfx_level` em FORMAT e MAX_MIP/MIN_LOD) | **PROVEN: `copy_mismatch=0` de 4096, 5/5** |
| `vkCmdCopyImageToBuffer`/leitura de imagem por descritor | **P6.6 BLOCKER RESOLVED** |
| `wrong_pixels=0` determinístico / `first_triangle=PASS` | **FOLLOW-UP REQUIRED** — bloqueado por cobertura do rasterizador (fora de escopo) |
| compute P5.2 | **PROVEN intacto**, 5/5 |
| controle stock | **PROVEN intacto**, sem mudança |

## 0p. P6.7 — variabilidade do rasterizador: investigada a fundo, causa não isolada (2026-09-23)

> **Causa encontrada em §0t (P6.9c):** bloco Samsung `CVC_*` não
> inicializado; o "corte" era bin pulado (`ALLOW_SKIP_BIN`).

Início obrigatório: leitura completa de `PORT_STATUS.md`, `STATUS.md` e
deste documento. Estado de partida confirmado intacto: cor provada correta
(P6.5), `vkCmdCopyImageToBuffer` provado correto (P6.6),
`copy_mismatch=0`/`guard_violations=0` sempre.

### Baseline: distribuição completa, não suavizada

10 execuções, mesmo binário: `206 186 206 112 0 206 186 206 206 206`.
`clip_primitives=1` em toda execução que produziu algum fragmento.
`copy_mismatch=0` e `guard_violations=0` sempre, independente de
`fs_invocations` — confirma P6.6 intacto durante toda a investigação.

### O achado central: o command buffer é byte a byte idêntico

Capturado (interposer LD_PRELOAD) o IB real de duas execuções consecutivas
do mesmo comando — uma com `fs_invocations=206`, outra `186`. `diff` entre
as duas capturas: a única diferença é o comentário de metadata do próprio
interposer (endereço de mmap do processo, naturalmente distinto). **Os 672
dwords do IB de draw capturado são idênticos, byte a byte.** Isso exclui
diferença nesses dwords como explicação do par 206/186; não exclui
preâmbulo indireto, chunks CS, metadata ou estado interno. P6.8 captura
essas superfícies adicionais até o limite observável.

### Padrão espacial: corte consistente perto do ápice, não ruído aleatório

`QUASAR_ROW_MAP` mostra cobertura linha a linha **idêntica** entre a
execução de 206 e a de 186 até a linha 39; na linha 40 a contagem cai pela
metade, e depois da linha 47 a execução de 186 simplesmente para de receber
fragmentos (o resto do triângulo, até o ápice em y=56, fica sem cobertura
naquela execução). Corte numa fronteira que varia de execução para
execução, mas sempre na mesma região geral — não corrupção espacial
aleatória.

### Três hipóteses testadas, três descartadas (uma com risco real)

Comparado o IB stock com o Quasar na vizinhança do draw real: ambos têm
**dois** `DRAW_INDEX_AUTO` (o primeiro roda antes até de `CB_COLOR0_BASE`
ser configurado em ambos os casos — não pode afetar o resultado visível,
presente no stock que funciona, não investigado mais). A diferença notada:
o stock emite `RELEASE_MEM`+`ACQUIRE_MEM` **imediatamente** após o segundo
draw, antes de tocar em qualquer coisa; o Quasar emite um `RELEASE_MEM`
solto (nunca aguardado por nada na IB) nesse ponto.

| Hipótese | Teste (knob off por padrão) | Resultado |
| --- | --- | --- |
| Múltiplos bins competindo | Decodificado `PA_SC_BINNER_CNTL_0` capturado (`0x19ffed20`) campo a campo | `BIN_SIZE=128×128` para framebuffer 64×64 — **um único bin cobre a imagem inteira**. Corrida entre bins estruturalmente impossível aqui. Linha fechada, não só descartada. |
| Desabilitar binning resolveria | `RADV_XCLIPSE_NOBINNING=1` força `radv_get_disabled_binning_state()` | **Travou o processo de teste** (`drm_syncobj_array_wait_timeout`, toda execução, inclusive processos seguintes do mesmo loop). Aparelho recuperado 100% após `kill -9`. Binning não é opcional neste chip — não seguir essa direção. |
| `FLUSH_AND_INV_CB_META`/`PIXEL_DATA` emitido após todo draw (não só o "clear draw", como o próprio comentário do código já dizia ser o ideal) está interferindo | `RADV_XCLIPSE_CBFLUSH_SKIP=1` | Sem hang, **sem efeito** na distribuição (10 execuções) |
| Falta barreira síncrona real logo após o draw (imitando o `RELEASE_MEM`+`ACQUIRE_MEM` imediato do stock) | `RADV_XCLIPSE_FORCE_FB_FLUSH=1`, `radv_cs_emit_cache_flush()` com `RADV_CMD_FLUSH_AND_INV_FRAMEBUFFER` logo após o draw | Sem hang, `copy_mismatch=0` preservado, **sem efeito** na distribuição (10 execuções) |

### Interpretação

IB de draw idêntico produzindo resultados diferentes + flush forçado sem
efeito + bin único restringem o espaço de hipóteses. Não provam que a
causa seja exclusivamente o rasterizador/firmware nem que outro estado ou
sequência de comandos não possa corrigi-la. A leitura causal antiga foi
rebaixada a hipótese por P6.8.

### Regressão

Compute P5.2: 11/11 execuções numericamente corretas (`wrong=0`); a mesma
instabilidade de cleanup pós-sucesso já documentada no P6.6 reapareceu,
sempre depois do resultado correto já impresso (confirmado com saída
completa, não truncada). Controle stock: `wrong_pixels=0
first_triangle=PASS`, inalterado.

### Classificação ao encerrar P6.7

| Item | Estado |
| --- | --- |
| IB determinística/byte-idêntica entre execuções com resultados diferentes | **PROVEN** |
| Padrão espacial (corte consistente perto do ápice, não aleatório) | **PROVEN** |
| Binning de bin único (descarta corrida multi-bin) | **PROVEN** |
| Desabilitar binning como direção de correção | **DISCARDED — hang, risco registrado** |
| Flush CB_META/PIXEL_DATA duplicado como causa | **DISCARDED — sem efeito** |
| Falta de flush síncrono pós-draw como causa | **DISCARDED — sem efeito** |
| Causa raiz da variabilidade de `fs_invocations` | **UNKNOWN — não isolada nesta sessão** |
| `vkCmdCopyImageToBuffer`/color export (P6.5/P6.6) | **PROVEN intacto** |
| compute P5.2 | **PROVEN intacto**, 11/11 |
| controle stock | **PROVEN intacto**, sem mudança |

Patch (três diagnósticos opt-in, nenhum promovido) e evidência bruta
completa em
[`p67-rasterizer-variability-20260923/`](../../../quasar/radv-integration/mesa-26.3-devel/p67-rasterizer-variability-20260923).

## 0q. P6.8 — sequência completa observável e vida útil (2026-09-23)

**Ainda não é PASS-A nem PASS-B.** Controle Samsung stock: 10/10 processos
novos com `fs=1152`, 1152 pixels vermelhos, 2944 pretos, 0 errados;
10/10 reenvios do mesmo CB e 10/10 CBs novos no mesmo processo também
passam. Quasar fresh original: `fs=206,312,186,186,186,186,186,206,206,186`,
com **uma** imagem perfeita (`fs=312` no run 02). Em todos os runs
completados: `copy_mismatch=0` e `guard_violations=0`.

Além dos IBs 24/672 DW diretos, P6.8 capturou o preâmbulo indireto
Quasar de 1232 DW e todos os chunks DRM CS. Os 13 artefatos BO pré-submit
foram idênticos em dez processos Quasar (incluindo resultados 206 e 186);
dois BOs de saída pós-submit diferiram. Reenvio do **mesmo CB** dez vezes
no mesmo processo/`VkDevice`/contexto produziu
`fs=206,206,186,206,186,206,206,186,206,186`: os 20 IBs diretos
(24/672 DW por submissão) e a estrutura dos chunks são idênticos. Essa é
a evidência central; não há inferência de que metadata ou comandos
implícitos do kernel também sejam idênticos.

Após remap físico MGFX2, `PA_SC_RASTER_CONFIG`, `PA_SC_AA_CONFIG`,
`PA_SC_MODE_CNTL`, `PA_CL_CLIP_CNTL`, viewport, screen/window/generic/vport
scissors e `PA_SC_BINNER_CNTL_0` têm os mesmos valores stock e Quasar
antes do draw final. Alguns desses registros estão **só no preâmbulo
indireto** Quasar e pareciam ausentes no IB de draw. Os `VS outputs` físicos
e metadata interna de bin/tile não foram capturados; contadores
`vs_invocations=3` e `clip_primitives=1` não bastam para prová-los iguais.

Comparação temporal: stock envia 2 DRM CS e 5 IBs diretos, com primeiros
IBs marcados `AMDGPU_IB_FLAG_EMIT_MEM_SYNC=0x40`; Quasar envia 1 CS com
2 IBs (`0x0`) e preâmbulo indireto. Após o segundo draw, stock usa
`RELEASE_MEM`+`ACQUIRE_MEM`; Quasar usa eventos/`RELEASE_MEM` e, mais tarde,
`WAIT_REG_MEM`. Não são sequências equivalentes.

Três A/B em ordem A1/B1/A2/B2, 10 processos por fase: adicionar flag
`0x40`, igualar guard-band clip V/H ao stock, e inserir par stock
`RELEASE_MEM`+`ACQUIRE_MEM` após draw. **Nenhum B produziu 10/10 imagens
corretas; todos rejeitados como fixes isolados.** Teste singular de
`VGT_SHADER_STAGES_EN=0x06412010` no draw final travou em
`vkQueueWaitIdle`; processo morto e aparelho recuperado, não repetir
nem promover. Não houve alteração do ICD, clearstate P6.3 ou workarounds
P6.5/P6.6/P6.7.

Limite: contexto novo dentro do mesmo processo, primitive export real,
metadata/tile internos e comandos implícitos não isolados. A hipótese de
estado/firmware interno é plausível, mas **não PROVEN**. P6.8 fica OPEN;
P7 recebe o blocker, sem timing hack. Distribuições por run, hashes,
timeline, valores de registros físicos, dumps e imagens estão no
[relatório e diretório de evidência](../../../data/devices/SM-S926B/2026-09-23-p68-raster-01/RESULTS.md).
O BPMD público do kernel retornou 10 snapshots pós-draw Quasar; a extração
sanitizada de MMIO global não revelou assinatura que separe pass/fail e
não inclui primitive export/metadata interna. Dumps brutos BO/task não
foram versionados.

## 0r. P6.9 (parte 1) — eixo D de vida útil e identificação dos BOs pós-submit (2026-09-24)

Duas hipóteses candidatas fechadas, causa raiz ainda **ANALYZED, NOT
PROVEN**. Ferramenta nova
[`quasar/tools/vk-triangle-context-matrix.c`](../../../quasar/tools/vk-triangle-context-matrix.c)
(binário separado, não modifica `vk-triangle-offscreen.c`): dentro de um
único processo e um único `VkInstance`, cria e destrói um `VkDevice`
completo — triângulo, submit, leitura — em cada iteração. Isola o eixo que
§0q deixou explicitamente não testado: *"contexto novo dentro do mesmo
processo"*.

Confirmado no código-fonte do RADV (`radv_device.c:1599`, nunca pulado
entre `VkDevice`s distintos porque `hw_ctx[]` começa `NULL` em cada struct
novo) que cada `vkCreateDevice` emite um `AMDGPU_CTX_OP_ALLOC_CTX` real
(`ac_linux_drm.c:321`) — contexto de kernel genuinamente novo, não
suposição. Controle stock: 10/10 `fs=1152` (valida a ferramenta). Quasar,
dois lotes de 10 (mesmo ICD `icd_fbflush.so`, SHA-256 inalterado):
`186,186,206,206,206,206,206,206,206,206` e `186×10` — **0/20 PASS**, mesma
assinatura 186/206 já conhecida, `guard_violations=0` e `status_word`
correto em todas. **Contexto de kernel residual dentro do processo:
REJECTED** como explicação isolada — o item nº2 dos "próximos passos" de
§0q fica fechado com resposta negativa direta.

Os dois BOs pós-submit que §0q mencionou sem identificar
(`unmap-0005-bo-0007-...0110000` e `unmap-0006-bo-0006-...0100000`, de
`analysis/bo-equivalence.tsv` do P6.8) foram identificados cruzando
tamanho/VA/momento de captura com o código-fonte: são exatamente
`image_mem` (0x4000B, imagem linear 64×64 sem padding de linha) e
`readback_mem` (0x5000B, arredondamento de página de
`pixel_bytes+2×GUARD_BYTES=0x4200`) — **o próprio resultado do render**,
não metadado oculto. As outras 13 BOs pré-submit permanecem byte-idênticas
em 10/10; nenhuma BO de metadata/tile não identificada existe dentro do
`bo_list` que o interposer do P6.8 já capturava.

Nenhum código do ICD mudou. Detalhe completo, tabela de classificação das
15 BOs e logs brutos em
[`data/devices/SM-S926B/2026-09-24-p69-context-bo-01/RESULTS.md`](../../../data/devices/SM-S926B/2026-09-24-p69-context-bo-01/RESULTS.md).
Restam não testados: primitive export real pré-rasterizador, comandos
implícitos do kernel fora do `bo_list`/IB observado, estado interno de
binning/tile/cache do silício, e a compatibilidade P5.2 no ICD gráfico
(distinta do ICD de compute isolado, já provado).

## 0s. P6.9 (parte 2) — padrão de blocos por tile e dois fixes de cache-policy (2026-09-24)

> **Corrigido em §0t:** os blocos eram bins pulados pelo `CVC_*`; `fs=1024`
> (grande) e `fs=312` (pequeno) são cobertura completa com cor constante. A
> mudança de **posição de bits** abaixo está errada — o 940 mantém
> `CB_RMI_GL2_CACHE_CONTROL` no layout GFX10.3; desfeita por padrão pelo patch
> 0016 (§0y). A de **valor** (`CACHE_NOA`=2) está certa. O próximo passo
> `CBGL2` ficou sem objeto.

**Corrige a leitura de P6.7**: o "corte perto do ápice" não é um efeito de
geometria. Rodando `QUASAR_BIG_TRIANGLE=1` (triângulo sem ápice estreito
dentro da viewport) o mesmo tipo de perda aparece — sempre como um bloco
retangular grande alinhado a 16 ou 32 pixels (ex.: `fs=704` perde colunas
32-47 nas linhas 8-15, colunas 32-63 nas linhas 16-31, etc.), nunca como
gradiente suave. Mais forte ainda: capturas independentes com o mesmo
`fs_invocations` produzem a **mesma imagem byte a byte** (4/4 capturas de
`fs=704` com SHA-256 idêntico) — não é ruído por pixel, é a seleção de um
entre um pequeno número de resultados discretos e internamente
determinísticos.

Decodificando `CB_RMI_GL2_CACHE_CONTROL` (offset `0x028410`, sem remap
Titan/MGFX2 confirmado em `ac_titan_kmap.h`) contra o comparador de
registros do P6.8: stock programa `COLOR_RD_POLICY=2`
(`UNCACHED_RD`), Quasar programava `1` (`CACHE_NOA`). Dois bugs reais
encontrados em `ac_cmdbuf.c` (`gfx10_init_graphics_preamble_state`), mesma
classe do fix de descritor do P6.6: (1) `V_02807C_CACHE_NOA_GFX10`(1) e
`_GFX11`(2) são valores numéricos diferentes no silício real, escolhidos
por `info->gfx_level` (mascarado GFX10_3) em vez de `info->desc_gfx_level`;
(2) a posição de bits de `COLOR_WR_POLICY`/`DCC_WR_POLICY` também muda
entre GFX10(.3) e GFX11, mesmo erro de seleção. Ambos corrigidos trocando
para `desc_gfx_level`. Um terceiro diagnóstico, `RADV_XCLIPSE_PS_PARTIAL_FLUSH`
(evento de dreno de shader-engine que o código já pede via `flush_bits`
mas nunca materializa no IB capturado — distinto do par stock
`RELEASE_MEM`+`ACQUIRE_MEM` já rejeitado em P6.8), também foi testado.

**Todos os três: REJECTED para a variabilidade de `fs_invocations`** — 10
execuções por geometria, mesma distribuição já conhecida, sem hang, sem
regressão (`guard_violations=0` mantido). Os dois fixes de `ac_cmdbuf.c`
foram mantidos como correção de encoding independente e evidenciada; o
knob de diagnóstico ficou desligado por padrão. Detalhe completo, tabelas
de cobertura por linha/coluna e capturas RGBA brutas em
[`data/devices/SM-S926B/2026-09-24-p69-cachepolicy-02/RESULTS.md`](../../../data/devices/SM-S926B/2026-09-24-p69-cachepolicy-02/RESULTS.md).
Patch:
[`p69-cachepolicy-fix-20260924/`](../../../quasar/radv-integration/mesa-26.3-devel/p69-cachepolicy-fix-20260924).

Próximo passo identificado, não testado: `RADV_XCLIPSE_CBGL2=1` — knob já
existente (`radv_queue.c`, `radv_xclipse_cb_gl2()`), nunca antes
exercitado, que troca a política de cache GL2 de CB/DB de STREAM+NOA para
LRU completo.

## 0t. P6.9c — causa da variabilidade: bloco CVC Samsung não inicializado (2026-09-27, SM-S721B)

**PROVEN no SM-S721B.** No 940, os dwords de contexto `0xdd..0xe3` não são os
`PA_SC_CLIPRECT_*_EXT` que o decoder do P6.8 mostrava: segundo o próprio
`gc_10_4_0_offset_m2.h`/`_sh_mask_m2.h` do kernel, são o bloco exclusivo
Samsung `CVC_*` (binning com buffer de visibilidade; `CVC_CNTL` tem
`ALLOW_SKIP_BIN` no bit 24). O stock os zera no preâmbulo e escreve
`CVC_CNTL=0x81000000` por draw; o Quasar não escrevia nenhum, e como
`CLEAR_STATE` é no-op no MGFX, herdava o estado do último cliente da GPU.

Com os sete `CVC_*` e `PA_SC_TILE_STEERING_OVERRIDE` zerados no ctx init
(patch 0008, knob 0009): **143/143** triângulos corretos nas duas geometrias,
contra 50/67 sem o fix; depois de uma execução stock, 0/141 falhas com o fix e
16/62 sem ele (Fisher ≈ 10⁻⁹). As falhas sem o fix reproduzem P6.7–P6.9:
`fs=206`/`red=752`, `fs=704`, zero fragmentos e travamentos. Isso explica as
quatro observações sem causa de §0p–§0s: blocos alinhados a 16/32 px (bins
pulados), poucos modos discretos e determinísticos, o mesmo CB variando, e
contexto/processo novo sem efeito (o estado vinha de fora do processo).

Correção de leitura: `fs_invocations` não se compara ao stock. Com imagem
100% correta o Quasar conta `fs=312` (pequeno) e `fs=1024` (grande).

A mesma sessão produziu a [auditoria de layout de
registradores](register-layout-audit-20260927.md) contra o header do kernel
do 940: 173 registros com layout diferente entre GFX10.3 e GFX11, dos quais
192 campos seguem GFX11, 305 GFX10.3 e 59 nenhum dos dois. Dois achados viraram
knobs desligados por padrão (0009): `RMILAYOUT=10` (desfaz a mudança de
posição de bits de §0s; padrão desde o patch 0016, §0y) e `RSRC4GS=11`
(`SPI_SHADER_PGM_RSRC4_GS` no layout do 940). Sem regressão e sem efeito no
triângulo.
[Resultados](../../../data/devices/SM-S721B/2026-09-27-p69c-01/RESULTS.md) ·
[patches](../../../quasar/radv-integration/mesa-26.3-devel/p69c-register-layout-20260927/README.md)

## 0u. P6.9d — CVC por padrão; export de cor não constante quebrado (2026-09-27, SM-S721B)

- **CVC por padrão (0010), PROVEN:** sem nenhuma variável, 30/30 (pequeno) e
  20/20 (grande) em pares `stock → Quasar`; com `RADV_XCLIPSE_CVCINIT=0`,
  8/10 e 6/10 com as falhas antigas.
- **Não há sombreamento 2×2:** com saída dependente do pixel o Quasar faz
  `fs=4096` como o stock; o `~1/4` só aparece com cor constante.
- **Novo bloqueio, anterior a P6.9c:** com `gl_FragCoord` ou varying na cor, R e
  B saíam sempre 0. Só a cor constante de P6.5 estava certa.
- Compute sem regressão atribuível (ABI `9/3/0`), mas com crashes de CPU
  intermitentes (`free(0x2a9)`, SPIR-V corrompido) — resolvidos em §0v.

[Resultados](../../../data/devices/SM-S721B/2026-09-27-p69d-01/RESULTS.md)

## 0v. P6.9e/f — overflow do preâmbulo e export de cor 4×f32 (2026-09-27, SM-S721B)

**PROVEN no SM-S721B, sem nenhuma variável de ambiente** (`icd_p69f`):

- **Heap (0011):** a tabela de ctx init do P6.3 era emitida num `ac_pm4_state`
  de 512 dwords; o preâmbulo usa 1201. `ac_pm4` só checa com `assert()`
  (removido por `b_ndebug=true`): 689 dwords escritos além do buffer em todo
  `vkCreateDevice` desde P6.3. Era a causa do `free(0x2a9)` e do SPIR-V
  corrompido. `malloc_debug`: 20/20 corrompidos antes, 0 depois.
- **Export de cor (0012):** o 940 só lê o primeiro VGPR de um export 16-bit
  empacotado (`const4` saía `40 80 40 80`). Varredura dos bits 10 e 12–23 do
  EXP: nenhum faz o hardware ler o segundo VGPR. No 940 os formatos 16-bit ABGR
  passam a `32_ABGR`. `const4`, gradiente de `gl_FragCoord`, varying e
  triângulo: **0 pixels diferentes do stock** em 12/12 comparações.
- Compute com os scripts originais: ABI `9/3/0`, P6 `35/2/0` (= S926B P5.2).

[Resultados](../../../data/devices/SM-S721B/2026-09-27-p69f-01/RESULTS.md) ·
[dados brutos P6.9e](../../../data/devices/SM-S721B/2026-09-27-p69e-01/README.md)

## 0w. P7.0 — Nível 1: 210/220 resultados idênticos ao stock (2026-09-28, SM-S721B)

**PROVEN, sem variável de ambiente** (`icd_p70n`, patch 0013). Bateria nova
[`quasar/tools/vk-scenes.c`](../../../quasar/tools/vk-scenes.c): 57 cenas (texturas,
depth/stencil, blending, MSAA, indexado/instancing/indirect, MRT, clears,
cópias, blits), cada resultado comparado byte a byte com o driver Samsung pelo
mesmo binário. **69/220 → 210/220.** Nove bugs corrigidos: runs de registros DB
no mapa MGFX (depth apagava a cor), alfa forçado pelo bit 20 de P6.5, NGG
culling (draws grandes perdidos), blending (FP16_ABGR + export 4×f32 com bit
23, como o stock), pares de VGPR no mesmo banco, FMASK/DCC em MSAA,
`CB_COLOR_ATTRIB` Samsung para 2×, alpha-to-coverage e depth bias D16. Filtro
linear em 16-bit norm/32-bit float/depth e MSAA 8× removidos (o hardware não
faz; o stock também não anuncia).

Os 10 restantes não são bugs do driver: formato de vértice que o stock não tem,
valor uint fora do intervalo, ±1 LSB em blit/resolve, parâmetros de aniso 16×.
Os pacotes `0x6A`/`0x9B` do stock são pares (offset, valor), não runs:
`pm4-state-diff.py`/`pm4-dump.py` decodificam assim desde então.

[Resultados](../../../data/devices/SM-S721B/2026-09-28-p70-level1/RESULTS.md) ·
[patch e ferramentas](../../../quasar/radv-integration/mesa-26.3-devel/p70-level1-20260927/README.md)

## 0x. P7.1/P7.1b — Nível 2: imagem na tela no GameNative; BC honesto (2026-09-29/30, SM-S721B)

> Snapshot de 29/30-09. A pendência x86 abaixo foi depois confirmada para
> p71e original no S721B (§0zb); o FPS do 0017 no S926B continua não medido.

- **P7.1 (0014), PROVEN:** o heap GTT é o único do 940 e era criado com flags
  0; nenhum tipo era `DEVICE_LOCAL` e a WSI do Mesa no Wrapper abortava em
  `wsi_select_memory_type`. Agora 9 tipos / 2 heaps, como o stock. No
  GameNative (`wrapper-gamenative`, driver carregado pelo adrenotools), o
  AIO-Graphics-Test de 64 bits roda DX9, DX10, DX11, DX12 (vkd3d), Vulkan e
  OpenGL (Zink) a 60 fps. `vk_ahb_probe` 30/30 (stock 22/3). Nível 1 sem
  regressão.
- **P7.1b (0015), PROVEN:** o RADV anunciava `textureCompressionBC` sem BC4–BC7
  amostráveis (o 940 só decodifica BC1–BC3, e `emulate_bc` nunca era
  atribuído). O DXVK usava BC5/BC7 e o NieR:Automata mostrava blocos de lixo.
  Agora segue `emulate_bc` (desligado; o Wrapper emula BCn, como com o stock).
- **Aberto:** jogos x86 de 32 bits (WoW64) a 1,6 fps com memória "auto" do
  Wrapper (dma-buf/AHB importados) e 60 fps com "opaque". Correções no driver
  (p71d/p71e) ainda não testadas.

[Resultados](../../../data/devices/SM-S721B/2026-09-29-level2-gamenative/RESULTS.md) ·
[análise do Wrapper](../../../quasar/docs/level2-20260929/informe-opus-wrapper-auto.md)

## 0y. Confirmação no SM-S926B a partir do repositório; patch 0016 (2026-10-01)

**PROVEN no SM-S926B.** Mesa `e1f3f372` limpo + série 0001–0015 compilados nesta
máquina, sem nenhum binário do colaborador (832/832, 0 warnings; recompilado
depois, mesmo SHA-256 — build determinístico). Mesmo `vktri` e mesmos SPIR-V do
P6.8 e do P6.9c.

- **Triângulo:** 40/40 com os padrões do ICD; com `RADV_XCLIPSE_CVCINIT=0`,
  2/20, e as falhas são as de P6.7–P6.9 **neste aparelho**: `fs=206/186`
  (pequeno), `fs=704/544` (grande), os mesmos valores de §0s.
- **Nível 1:** 210/220 contra o stock, as mesmas 10 diferenças e a mesma
  diferença de capacidade do S721B; stock × stock 220/220.
- **Compute:** ABI `9/3/0`, P6 `35/2/0`.
- **Patch 0016:** `RMILAYOUT` passa a padrão. Capturado com o interposer: o ICD
  escreve `CB_RMI_GL2_CACHE_CONTROL=0x00800040` como o stock (`0x00880004` com
  `RADV_XCLIPSE_RMILAYOUT=11`, o ramo do 0007). Nível 1 220/220 contra o ICD
  anterior; triângulo e compute inalterados.

[Resultados](../../../data/devices/SM-S926B/2026-10-01-p71b-confirm-01/RESULTS.md) ·
[patch 0016](../../../quasar/radv-integration/mesa-26.3-devel/rmilayout-default-20261001/README.md)

## 0z. P7.2 — auditoria DXVK/64-bit (2026-10-01, SM-S926B)

**Medido, compatibilidade OPEN; ICD 0016 inalterado.** Coleta de anúncios:
223 extensões/440 campos booleanos no Quasar, 154/314 no stock; 184 formatos
core, limites, queues, heaps/tipos. Tudo anunciado permanece não provado
até execução específica. O build nativo não anuncia BC completo nem WSI
surface/swapchain necessários ao DXVK oficial v2.7.1/v3.1.1; não confundir
esse limite com o caminho Wrapper do Nível 2 histórico.

- TF: captura 8 vértices e resume para 12 falham no Quasar; stock passa.
  Submit/queue idle completam, output sentinel e counter=0, query NOT_READY.
  Timeout exploratório foi da query WAIT, não evidência de hang de GPU.
- Robust/null SSBO: PASS, OOB zero/store descartado, guardas intactas.
- Quatro casos compute R32_UINT image/texel/OOB/null: padrão FAIL, exigindo
  wave64 PASS, mesmo shader/modo via push constant. Não é uma falha de todas
  as texturas fragment; o Nível 1 permanece igual. Image-store writeback ainda
  NOT TESTED.
- UBO/SSBO dynamic (offset=256), array SSBO não uniforme de quatro slots e
  dispatch indireto após transfer barrier: PASS. Não prova update-after-bind,
  runtime arrays, partially bound ou synchronization2.
- Regressão: stock × Quasar **210/220**, Quasar anterior × atual **220/220**,
  stock × stock **220/220**; triângulo 10/10 por driver; ABI 9/3/0, P6 35/2/0.

Nenhuma mudança em Mesa/ACO/Quasar install path. 32-bit/WoW64 adiado pelo
usuário. Não havia S721B conectado; GameNative/Winlator e workloads 64-bit no
S926B ainda NOT TESTED. Próximo: TF, isolamento de wave/ISA, requisitos DXVK
apenas anunciados e versões/capacidades da fronteira Wrapper.

[Matriz/inspeção de fontes](../../../quasar/docs/dxvk-compatibility.md) ·
[resultados, brutos e reprodução](../../../data/devices/SM-S926B/2026-10-01-p72-dxvk-audit-01/RESULTS.md)

## 0za. P71f / 0017: memória p71e reconstruída (2026-10-01)

**IMPLEMENTED / PROVEN nos casos medidos no S926B.** Foreign DMA_BUF
recusado antes do winsys, AHB host-visible recusado, tipos importáveis
coerentes, opaque preservado. RMILAYOUT=1 mantido, sem alterações em ACO,
PM4 ou backend Quasar. Overrides ambiente/Android e sua precedência passam.
Opaque placed CPU↔GPU e DMA_BUF nativo export/import passam sem erros ou
violação de guardas; imagens AHB direct/blit 14/14. ZIP stripped carrega pela
HAL e executa AHB/opaque. Triângulo 10/10 contra 10/10 do 0016, Nível 1
220/220 igual ao 0016 / 210/220 contra stock, ABI 9/3/0, P6 35/2/0.
P7.2 mantém 3/9 padrão e 7/9 wave64; TF/imagens padrão não corrigidos.
Replay dos 17 patches sobre a base gera os mesmos 98 arquivos do build.
**FPS do 0017 / auto real do Wrapper no S926B NOT TESTED**, sem instalação nos apps.
[Resultados](../../../data/devices/SM-S926B/2026-10-01-p71f-memory-fix-01/RESULTS.md).

## 0zb. P7.1e confirmado e fonte original publicada (2026-10-01, PR #4)

**PROVEN no teste relatado no S721B:** TestD3D x86/DX9 passou de 1,6 a
55–60 fps com auto, p71e original, GameNative/Bionic, Proton 10 ARM64EC e
DXVK 2.7.1. Ganho atribuído ao fix de memória portado no 0017. Regressão
p71e × p71b 220/220, contra stock 210/220, ABI 9/3/0, P6 35/2/0.
O novo diff original é referência contra 0001–0015, não altera a série
0001–0017 e não substitui RMILAYOUT=1. Política principal coincide; detalhes
de gate, fallback e parsing diferem. Não comprova FPS do binário 0017.

No S926B, GTA SA parou antes do Vulkan (`wine` não encontrado, status 255).
O ZIP v0.1.7 contém o SO stripped 0017 correto; ainda falta confirmar a
identidade do SO instalado e executar o workload. P7.2 permanece OPEN.
[Revisão e diagnóstico](../../../quasar/docs/p71e-source-review-20261001.md) ·
[relato S721B](../../../data/devices/SM-S721B/2026-09-29-level2-gamenative/RESULTS.md).

## 0zc. GTA SA com 0017 no S926B: imagem inicial, depois congelamento

**TESTED / FAIL neste cenário.** GameNative 1.2.1/Bionic, Proton 10 ARM64EC-2,
DXVK 2.7.1 GPLAsync, FEX 2605 EXTREME, auto, ID `Quasar-v0.1.7-0017-r2`.
Aviso do filtro 0017 presente e imagem 3D inicial; depois frames zeram com
áudio/processo vivos. XServer acusa `BadImplementation`, opcode −103, às
14:47:52; fonte pública mapeia esse opcode a Present, mas o minor opcode
não foi capturado. A/B do usuário: Samsung funciona mudando só o driver.
Investigar diferença Quasar/Wrapper em apresentação/sync/memória; não
atribuir apenas ao app nem concluir GPU fault pela métrica de 100% isolada.
Contador inicial/overlay ~60 não prova gameplay estável. Nenhum código mudou.
[Relatório e controles](../../../data/devices/SM-S926B/2026-10-01-gta-sa-gamenative-01/RESULTS.md).

## 0zd. GTA SA com DXVK info: device loss e controle Samsung capturado

**TESTED / FAIL no Quasar, causa OPEN.** Runtime `v2.7.1-1-gplasync` x86,
Proton 10 ARM64EC-2, auto. Dois lançamentos registram
`VK_ERROR_DEVICE_LOST` na submissão/WSI às 18:52:02 e 18:54:56, cerca de
10 s após reset D3D9. Samsung foi capturado entre eles: mantém frames após
reset com os mesmos parâmetros D3D9 solicitados, sem loss na janela curta.
O A/B não é replay de duração/entradas idênticas nem prova de estabilidade geral.

**Corrige a pista §0zc:** `BadImplementation`, opcode −103, ocorre também
no stock sem parar os frames, e no início dos lançamentos Quasar. Não
discrimina a falha nem justifica corrigir o XServer por essa linha isolada.
O reset D3D9 não demonstra reset do kernel. `dmesg` negado sem root;
device loss lógico não prova perda física da GPU.

DXVK ativa `descriptorBuffer=1` no Quasar, com heaps 32/4096 KiB, mas 0
no Samsung. GPL e presentId/presentWait são 1 nos dois. Próximo teste:
`DXVK_CONFIG` com `dxvk.enableDescriptorBuffer = False`, confirmar feature=0
no log, preservar o restante e repetir o mesmo ponto. **NOT TESTED**, não fix
confirmado. O array/dynamic P7.2 usa descriptor sets, não prova esta API.
Nenhum driver, pacote ou parâmetro foi alterado; logs privados ficaram locais.
[A/B, diferenças, hashes e plano](../../../data/devices/SM-S926B/2026-10-01-gta-sa-dxvk-info-02/RESULTS.md).

## 0ze. 0018: import FD GPU 32-bit corrigido, GTA ainda FAIL

**PROVEN nativamente no SM-S926B, Android 16, sem root.** Descriptor heap
OPAQUE_FD exige tipo 2/mask 0x4. No 0017, high32 importado era `ffff8001`,
fora da janela original `ffff8000`; o reprodutor recusou antes de submeter.
O 0018 propaga `RADEON_FLAG_32BIT` do memoryType só no 940 e valida high32
com cleanup. VA agora `0xffff800000600000`, dispatch em 0/4096/4194272:
wrong=0/guards=0. Nenhum PTE/cache policy, encoding ou wave64 global mudou.

Matriz descriptor (SSBO64, storage image R32_UINT local1/local64, sets e
buffers, controles Samsung): 13 PASS/1 SKIP. Samsung externo SKIP sem tipo
coerente neste harness; Samsung não externo usa descriptor buffers e PASS.
Regressão 0017 × 0018 220/220, stock × 0018 210/220, triângulo 10/10
por ICD, AHB 14/14, ABI 9/3/0, P6 35/2/0. P7.2 3/9 padrão, 7/9 wave64.
Replay 18 patches/100 arquivos, RMILAYOUT e política 0017 preservados.

**GTA / 0018: TESTED / FAIL.** Novo ID/path carregado, com descriptorBuffer=1
loss às 20:05:35.653; segundo lançamento lê `DXVK_CONFIG` e =0, mas loss
às 20:10:14.435 (11,407 s após reset D3D9). Off sozinho não resolve.
Retorno breve relatado ao tirar print não demonstra recovery do VkDevice.
O A/B auto × opaque proposto aqui foi coletado depois e também falhou (§0zf).
Fonte SGPU em `Documents/xclipse` analisada, não identificada como firmware
instalado; comentário de timeout stale não é prova de watchdog de 10 s.
[Fix, matrizes, kernel, pacote e dois testes GTA](../../../data/devices/SM-S926B/2026-10-01-gta-import-va32-03/RESULTS.md).

## 0zf. GTA opaque/off FAIL; diag1 registra primeira falha

Quasar 0018, opaque e descriptorBuffer=0 efetivo: loss 12,082 s após
Device reset. Auto/off e auto/on também falharam. Root cause OPEN.
Não retestar esses controles como se ainda faltassem.

Addon separado sobre 0001–0018: histórico 256 eventos em RAM, dump na
primeira falha instrumentada, até oito marcadores por processo. Retorno
bruto/errno/duração de submit e sync, handles/points, até quatro IBs,
arquivo/linha de queue/device loss e consulta de reset após submit falhar.
stderr/logcat ERROR, ligado por padrão. Não muda timeouts/features/PM4;
não é fix de GTA nem garantia de VM-fault/shader culpado. Pode não despejar
o ring se a chamada nunca retornar erro ou o processo morrer abruptamente.

Compilação, ZIP, replay 18+1/105, parser 6/6 e verificador do selftest 4/4 PASS.
Selftest CPU no S926B ligado/desligado exit 0: 256 eventos ordenados,
errno preservado, oito falhas sintéticas, canais stderr/logcat equivalentes.
Coletor real PASS; captura atual sem marcadores diag1 do GameNative.
**ICD/GTA diag1 NOT TESTED**, não herda a regressão GPU do 0018 puro.
ZIP novo no PC e Download do aparelho, hash conferido, ainda precisa seleção
manual do ID Quasar-v0.1.8-diag1. Manter opaque/off e coletar ao parar vídeo.
[Fonte, evidência CPU, hashes, coleta e limites](../../../data/devices/SM-S926B/2026-10-01-gta-diag1-04/RESULTS.md).

## 0zg. Ludashi: duas APIs/bitness, corrupção e device loss

Cuphead DX11/x64 e GTA SA DX9/x86 no S926B, Quasar 0018 identificado pelo
SO instalado: **TESTED / FAIL**, embora iniciem/alcancem gameplay pelo relato.
Screenshots preservados, conteúdo periódico corrompido e UI Android legível.
Cuphead perde o device 74,006 s após Game header; GTA 55,951 s após header,
55,451 s após reset D3D9. Não é evidência de watchdog universal de 10–12 s.
Stock sem device loss em janelas 110,057 s / 84,608 s de logs, sem corrupção
pelo relato. Não declarar FPS, CTS ou estabilidade global por esse controle.

Proton 11.0-2-arm64ec-1, DXVK 2.3/2.3.1 GPLAsync, auto/BCn=3 nos quatro
lançamentos. Não é o mesmo runtime do GameNative anterior. Shader/runtime
e recurso efetivo podem diferir entre drivers mesmo com o mesmo menu de configs.
Priorizar recursos/imagens/descriptors/addressing/layout/lifetime/sync;
causa primária OPEN, não atribuir só a bitness, BCn, TF, DCC ou FMASK.
Crashes Java/AAudio de 20:43/20:44 são PIDs anteriores, separados da tabela.

Todos os buffers (~124 MB) e logs disponíveis salvos antes de liberar ADB,
íntegros privados/ignorados. Publicados resumo whitelist e três screenshots.
**Diag1 continua NOT TESTED nos jogos**; para Ludashi manter auto/BCn=3 e
trocar apenas ICD. Coletor aceita `-Package com.ludashi.benchmark`.
[Quatro sessões por PID, identidades, hashes e hipóteses](../../../data/devices/SM-S926B/2026-10-01-winlator-games-05/RESULTS.md).

## 0zh. Cuphead diag1 e fix 0019 de descriptor pool (2026-10-01)

**Cuphead diag1 TESTED / FAIL:** first fault sync.materialize ETIME após
~5,08 s; ring completo, CS ioctl anterior aceito, conclusão GPU não provada.
Artefato constante pelo relato. Guest PID491 ~2,42 GiB no contador GPU;
pressão do sistema observada, leak/causa física não demonstrados.

Separadamente, Wrapper + camada BCn instalada, explicitamente ativada no
probe, crashava em BC3 após BC1: pool esgotado retornava FRAGMENTED_POOL,
camada recuperava só OUT_OF_POOL e atualizava set nulo. **Crash CPU distinto
do timeout GPU do jogo.** 0019 corrige retorno/cleanup/arena, preservando
fragmentação real. Quatro rodadas/40 readbacks/256 MiB extras PASS 0/0.
Native pool PASS; 220/220 contra 0018, 210/220 stock, triângulos/AHB/imports
PASS. ABI/P5/P6/P7.2 dedicados não repetidos nesta rodada.

Série atual 0001–0019, replay 19/102; addon separado diag2 19+1/107.
ZIP completo diag2 enviado ao telefone, sem importação/seleção automática.
**Gameplay/visual e GPU diag2 NOT TESTED** no fechamento; usuário retoma
teste, probes concorrentes suspensos. Mesmas configurações Ludashi, só ICD.
[Logs, fonte, memória, hashes e pendências](../../../data/devices/SM-S926B/2026-10-01-cuphead-pool-06/RESULTS.md).

## 6. Próximo passo

Atualizado em 2026-10-01, depois de §0zh:

Prioridade de jogo: **testar ZIP diag2/0019 enviado**, mantendo configurações.
Cuphead diag1 já forneceu first fault de sync; 0019 corrigiu pool/BCn no probe,
não demonstrou correção de jogo/artefato. Colher diag2 e comparar sintomas.
No **Ludashi**, manter sua baseline observada auto/BCn=3, Proton 11 e DXVK
2.3.x. Não aplicar à reprodução nova as configurações do outro app.

1. **TF/counter/query:** capturar o reproducer stock/Quasar e corrigir a
   fronteira MGFX; o gate gfx_level/GDS é hipótese, não fix pronto.
2. **Compute image padrão:** isolar wave/ISA; required-wave64 é evidência,
   não solução global instalada.
3. **DXVK/Wrapper 64-bit:** identificar versões e exercitar descritores,
   sync/pipeline, GS/tess e workloads no S926B; Winlator precisa teste próprio.
4. **Regenerar o patch 0014** a partir da árvore de build do colaborador
   (cabeçalho de hunk errado; ver [índice da série](../../../quasar/radv-integration/mesa-26.3-devel/README.md)).
5. Avaliar `RSRC4GS=11` com A/B do Nível 1 e matriz compute.
6. Limpeza: o `gfx10_export_encoding` morto em `aco_ir.cpp` e o knob de bits do
   EXP de P6.5.
7. Nível 2 no SM-S926B, CTS focado e mais aplicações reais.

32 bits/WoW64/imported-memory adiado por pedido do usuário. A nota histórica
§0x de p71d/p71e não descreve o status da investigação posterior:
[informe do Wrapper](../../../quasar/docs/level2-20260929/informe-opus-wrapper-auto.md) registra
p71d testado sem efeito. O fix completo p71e foi depois reconstruído no
0017 (§0za), mantendo RMILAYOUT; política e GPU transfers provadas no S926B.
O PR #4 confirmou o ganho de auto/TestD3D x86 com p71e original no S721B
(§0zb). Depois, GTA SA com 0017/r2 iniciou e mostrou imagem, mas congela
(§0zc–§0zd); gameplay/FPS estável não provado. O erro antigo de Wine faltante
foi superado por Proton. Samsung e DXVK info capturados; auto × opaque/off
já falhou no 0018. Próximo é diag1 com a baseline de cada app, sem misturar
inputs/runtimes entre GameNative e Ludashi. [Escopo](../../../quasar/docs/p71e-source-review-20261001.md).
Ver [fix e regressão](../../../data/devices/SM-S926B/2026-10-01-p71f-memory-fix-01/RESULTS.md).

Knobs já medidos e sem efeito, para não serem repetidos: `DESCGFX` 10/11,
`TEXIT256`, `RADV_DEBUG=nodcc`, `nofastclears`, `nodcc,nofastclears`
(P6.2), `RADV_XCLIPSE_NOBINNING` (trava), `CBFLUSH_SKIP`, `FORCE_FB_FLUSH`
(P6.7), `EMIT_MEM_SYNC`, guard-band, `RELEASE_MEM`+`ACQUIRE_MEM` (P6.8),
`PS_PARTIAL_FLUSH` (P6.9).

## 7. Reprodução

```
adb shell setprop debug.radv_xclipse_log 2
cd /data/local/tmp/quasar-gfx-20260921
QUASAR_GPU_FILL_IMAGE=1 QUASAR_LINEAR_IMAGE=1 ./gfx/vktri ./icd.so \
    ./gfx/triangle.vert.spv ./gfx/triangle.frag.spv
```

Modos diagnósticos do harness: `QUASAR_FILL_ONLY`, `QUASAR_BARRIER_ONLY`,
`QUASAR_NO_DRAW`, `QUASAR_NO_COPY`, `QUASAR_LOAD_DONT_CARE`,
`QUASAR_LINEAR_IMAGE`, `QUASAR_QUERY_PROBE`, `QUASAR_CLEAR_IMAGE`,
`QUASAR_CPU_SEED_IMAGE`, `QUASAR_ALIAS_BUFFER`, `QUASAR_GPU_FILL_IMAGE`.

## 0i. Correção grave: o registro do Titan/MGFX2 já estava ativo, e a fonte comitada estava incompleta (2026-09-22)

Um amigo do usuário rodou o pacote de coleta (§0h) num **SM-S721B — mesmo SoC exato do S926B**
(`ro.hardware=s5e9945`, Exynos 2400/Xclipse 940). Resultado, com o mesmíssimo `icd.so`:

```
pipeline_stats ia_vertices=3 vs_invocations=3 clip_invocations=1 clip_primitives=1 fs_invocations=0
```

**Falha idêntica em hardware físico diferente.** Descarta definitivamente peça defeituosa: é
sistêmico no RADV/ACO para este chip, não uma unidade específica.

O log `RADV_XCLIPSE` desse aparelho trouxe uma linha que **nunca apareceu em nenhuma captura
nossa**:

```
[XCLIPSE] TITAN regmap: 337 ctx + 13 sh entries move, 62 warnings, fatal=no
[XCLIPSE] MGFX2 kernel register map LEVEL 10 (from default), suppress=1 (from default)
```

Isso contradiz diretamente §0b/§0c, que concluíram (por leitura do código clonado do Mesa upstream
+ o patch então commitado) que o remap do Titan nunca ativa para `AC_XCLIPSE_940` e que o fix
daquela sessão era inerte no nosso hardware. **Essa conclusão estava errada** — não por raciocínio
ruim sobre o código lido, mas porque **o código lido não era o mesmo que gerou o `icd.so`
comprovado**. Faltava um bloco inteiro no patch commitado.

### O que estava faltando

Comparado o hash do `icd.so` comprovado (usado neste projeto inteiro, inclusive por este amigo)
contra builds órfãos numa pasta de cache local (`%TEMP%/quasar-external-refs/`, sobrevivente de
uma sessão anterior) — `build-mesa263-patch-verify-02/src/amd/vulkan/libvulkan_radeon.so` bate
**byte a byte**. Sua fonte, `mesa263-patch-verify-01`, tinha 284 linhas de diferença contra o
patch commitado (`0001-xclipse940-quasar.patch` no commit anterior a esta sessão) — preservadas em
[`recovered-20260922/0001-xclipse940-quasar-as-tested.patch`](../../../quasar/radv-integration/mesa-26.3-devel/recovered-20260922/0001-xclipse940-quasar-as-tested.patch).
As três partes que faltavam:

1. **`ac_gpu_info.c`, bloco `AC_XCLIPSE_940`** (o que virou "Magellan" nos comentários): arma
   `ac_titan_regmap_active`/`ac_titan_regmap_level` diretamente para o 940, gated por
   `RADV_XCLIPSE_MGFX2` (default LEVEL 10, ligado por padrão — não opt-in). Justificado com
   evidência real do vendor, não por analogia entre chips: *"Xclipse 940 (MGFX2) usa os mesmos
   offsets de registrador que o MGFX1 para todo registrador compartilhado entre
   `gc_10_4_0_offset_m1.h` e `gc_10_4_0_offset_m2.h` (3740/3740 nomes, nenhum offset diferente)"*.
   Mantém `info->family == CHIP_VANGOGH` deliberadamente, preservando o caminho de compute já
   provado.
2. **`radv_emit_viewport_state()`**: `if (pdev->info.gfx_level >= GFX12 || ac_titan_regmap_active)`
   — a condição que faltava no que eu tinha lido hoje, que fazia o viewport sempre cair no ramo
   GFX10_3 (6+2 runs separados) mesmo com o regmap ativo.
3. **`radv_gfx6_emit_fb_color_state()`**: um caminho inteiro, gated por
   `ac_titan_regmap_active && ac_titan_regmap_level >= 9`, que emite cada registrador
   `CB_COLOR0_*` **individualmente** (bloco de 9 dwords) em vez de um run sequencial de 11 — porque
   um run não pode ser remapeado se o destino não permanece contíguo.
4. Dois workarounds 940-específicos em `SPI_PS_INPUT_ADDR`/`SPI_PS_INPUT_ENA` (colisão de bit
   `LINE_STIPPLE_TEX_ENA`/`PERSP_SAMPLE_ENA`) e a correção do registrador de endereço alto do
   estágio de geometria mesclado (`SPI_SHADER_PGM_HI_ES`, não `SPI_SHADER_PGM_RSRC3_GS`).

### O que isso muda, e o que não muda

**Não muda**: o isolamento de §0g continua de pé — `clip_primitives=1`, `fs_invocations=0`, medido
com o `icd.so` que **já tinha tudo isso ativo**. Ou seja, viewport GFX12-interleaved, CB_COLOR
registrador-a-registrador, os workarounds de PS input e o registrador de endereço alto corrigido —
tudo isso já estava rodando durante toda a investigação desta sessão, e mesmo assim o rasterizador
não gera amostra nenhuma. Isso não é um caminho novo para tentar; é a prova de que já tentamos
(sem saber) e ainda falha.

**Muda**: minha atribuição em §0c/§0d de que "o remap do Titan nunca ativou no nosso hardware" e
"não existe medição 940-específica" — ambas erradas. Existe, sim, uma medição real (o
`gc_10_4_0_offset_m1.h` vs `_m2.h`, 3740/3740) feita numa sessão anterior e nunca commitada.

### Ação tomada

- Recuperada a fonte completa (`mesa263-patch-verify-01`) de uma pasta de cache temporária antes
  que fosse perdida, e preservada em
  [`recovered-20260922/`](../../../quasar/radv-integration/mesa-26.3-devel/recovered-20260922).
- Reconstruído `radv-xclipse/` a partir dela (não do patch commitado, que estava incompleto).
- Meu trabalho de identidade "Magellan" (§0d) reaplicado por cima, sem tocar no mecanismo já
  testado: `CHIP_MAGELLAN` continua existindo como identidade disponível, mas o caminho real e
  ativo por padrão para o 940 é o gate `RADV_XCLIPSE_MGFX2` existente, que mantém
  `info->family == CHIP_VANGOGH` de propósito. `ac_magellan_regmap.h` permanece como um scaffold
  vazio (identidade) para qualquer registrador que um dia se prove **não** compartilhado entre
  MGFX1 e MGFX2 — não uma tabela nova para o que já está resolvido.
- `0001-xclipse940-quasar.patch` regenerado a partir da árvore corrigida.

### Lição para o método

Um binário testado e "comprovado" precisa ter sua fonte **commitada junto**, não só referenciada.
Cache local (`%TEMP%`) não é controle de versão — quase perdi 284 linhas de trabalho real, já
medido contra o kernel vendor, por elas terem ficado só numa pasta temporária de uma sessão
anterior. A partir de agora, todo patch usado para um `icd.so` chamado de "comprovado" precisa
estar no commit antes de o binário ser tratado como baseline.

## 0j. Captura DRM stock sem root e controle positivo completo (2026-09-22)

O limite descrito em §0g foi superado sem debugfs: um interposer Android por
`LD_PRELOAD` passou a observar `ioctl`/`mmap`/`munmap` na UAPI DRM, relacionar
GEM handles às VAs e copiar os IBs imediatamente antes de `DRM_AMDGPU_CS`. O
modo opcional `QUASAR_IB_CAPTURE_BOS=1` também preserva BOs mapeados antes do
`munmap`. A ferramenta só lê e copia; não altera o submit.

O harness ganhou a opção `system`, que abre `libvulkan.so` e usa
`vkGetInstanceProcAddr`. Assim, a execução stock e a Quasar compartilham o
mesmo SPIR-V, vertex buffer, render pass, query e validador de pixels. O stock
no próprio S926B é controle positivo:

```text
pipeline_stats ia_vertices=3 vs_invocations=3 clip_invocations=1 clip_primitives=1 fs_invocations=1152
framebuffer_readback red_pixels=1152 black_pixels=2944 wrong_pixels=0 guard_violations=0
first_triangle=PASS wrong_pixels=0 guard_violations=0 gpu_completed=1
```

Foram capturados cinco IBs stock resolvidos. O draw está no quinto. Também
foram capturados quatro snapshots do BO de shader `VA=0x100040000`; o último
contém VS/NGG em `+0x000` e PS em `+0x200`. O driver stock mede:

- `vulkan.samsung.so` SHA-256
  `34F419064DBBB635FB67F8926A8A3360CA96EB7BC38F862AE5CE832986F0089B`;
- GNU build ID `7b6134ba45f561f28b006e07ef075b4d4c429bcd`;
- snapshot final do BO de shader SHA-256
  `1A506863E269BBDB561A9C468C72A6741B714812D5602BA0A5A8CA5A4218E9AF`.

O PS stock no offset `0x200` começa por
`b080200a bf840003 7e000280 f8b2180f 00000000 bfb00000`. A captura mostra uma
diferença estrutural maior no pre-raster: primitive export direto, sem LDS, e
11 user SGPRs no stock, contra o lowering NGG genérico do ACO/Quasar, com LDS
e outra ABI de user SGPRs. Isso torna inválido simplesmente injetar o binário
stock no RADV: os descritores e user data que ele consome não são os mesmos.

O decoder PM4 usa `sid.h` e `amdgfxregs.h` gerados pelo Mesa. Para o Xclipse é
obrigatório aplicar o remap MGFX/Titan antes de interpretar o nome físico; o
nome do registrador lógico sozinho pode parecer deslocado.

## 0k. Igualdade parcial de estado não fecha o triângulo

No build experimental, depois de comparar os endereços físicos, ficaram
iguais ao stock:

| Estado | Stock | Quasar experimental |
| --- | ---: | ---: |
| `VGT_SHADER_STAGES_EN` | `0x06412010` | `0x06412010` |
| `VGT_GS_ONCHIP_CNTL` | `0x10020040` | `0x10020040` |
| `VGT_GS_INSTANCE_CNT` | `0x00000000` | `0x00000000` |
| atributo/swizzle físico de cor | `0x0105c000` | `0x0105c000` |

A última palavra substituiu o valor Quasar anterior `0x05a58000`: o stock usa
`ADDR_SW_4KB_R_X` (mode 23), sem FMASK e sem CMASK alinhado. O experimento no
addrlib/ac_surface/ac_descriptors produziu `size=16384`, `alignment=4096` e a
palavra exata, mas ainda não produziu pixels.

Resultado reproduzido seis vezes com `RADV_DEBUG=nocache`:

```text
pipeline_stats ia_vertices=3 vs_invocations=3 clip_invocations=1 clip_primitives=1 fs_invocations=0
framebuffer_readback red_pixels=0 black_pixels=0 wrong_pixels=4096 guard_violations=0
first_triangle=FAIL
```

Uma única execução, logo após `RADV_DEBUG=shaders,nocache`, registrou
`fs_invocations=312`; o readback continuou todo zero e as seis repetições
seguintes voltaram a zero fragmentos. Classificação: observação intermitente,
**NOT PROVEN**. Ela não promove raster, fragment shader nem color write.

Diagnósticos adicionais confirmam execução da fila
(`command_status_word=0x12345678`) e guardas intactas. Imagem linear sem seed
fica zerada; imagem linear semeada pela CPU e relida por alias buffer preserva
4096 pixels pretos; fill por buffer antes do draw também sobrevive sem ser
substituído. Clear/fill por caminho de imagem optimal ainda volta zero.
Portanto existem pelo menos duas frentes abertas: primitive export/raster
instável e acesso/color write de imagem. Nenhuma deve ser chamada de PASS
porque a outra avançou uma vez.

Os experimentos Mesa desta rodada não foram promovidos ao patch reproduzível:
incluíam binner/VRS/AA/NGG, WGP/workgroup, PS input, flushes e superfície
`4KB_R_X`, mas nenhum conjunto teve resultado causal. Uma tentativa wave32
travou a query e foi removida; `RADV_DEBUG=nongg` já tinha travado antes. O
repositório guarda apenas as ferramentas de diagnóstico e a evidência.

A autoridade condensada, com todos os hashes e classificação, é
[`2026-09-22-p62-graphics-capture-01/RESULTS.md`](../../../data/devices/SM-S926B/2026-09-22-p62-graphics-capture-01/RESULTS.md).
