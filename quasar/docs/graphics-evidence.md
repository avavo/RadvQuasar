# Caminho gráfico no Xclipse 940 — tabela de evidência

Atualizado em 2026-09-22. Aparelho: SM-S926B (`RQCWC05E23D`), `s5e9945`,
`chip_rev=0x02600200`, `model=940`, `gfx_level=13` (GFX10_3) com
`gfx11_shader_core=1` e `desc_gfx_level=14` (GFX11).

Estados: `PROVEN` (medido no aparelho), `IMPLEMENTED` (existe, não provado),
`ANALYZED` (lido no código/trace, não executado), `UNKNOWN`, `UNSUPPORTED`.

Nada aqui é `PROVEN` sem uma linha de saída do aparelho que o sustente.

## 0. Onde o triângulo morre (medido)

`VK_QUERY_TYPE_PIPELINE_STATISTICS` no próprio draw, com o ACO:

```
ia_vertices=3  vs_invocations=3  clip_invocations=1  fs_invocations=0
```

Os três vértices entram, o vertex shader roda nas três invocações, e o clipper
recebe **uma** primitiva. Nenhum fragmento é gerado. O triângulo morre entre o
clipper e a rasterização, antes de qualquer escrita de cor.

Isso reordena tudo o que vem abaixo: o color attachment e o descritor de imagem
são problemas reais e medidos, mas **não** são o que impede o primeiro triângulo.
Nada seria escrito de todo modo, porque não existe fragmento.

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
ele não é o bloqueador do primeiro triângulo: o draw nem chega a produzir
fragmentos.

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
[`quasar/scripts/collect-gpu-diagnostics-termux.sh`](../scripts/collect-gpu-diagnostics-termux.sh)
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

## 6. Próximo passo

O alvo mudou com §0: não é mais o descritor de imagem, é **por que o scan
converter não emite amostras**. Duas coisas, nesta ordem, ambas de leitura e
nenhuma especulativa:

0. **Feito, por leitura de código-fonte** — ver §0b: o remap do TITAN existe
   completo mas nunca é chamado no caminho de emissão por-draw. Fix escrito e
   em teste no aparelho.

1. **Ler o descritor de imagem que o hardware recebe** (para a frente de
   imagem, que segue valendo), corrigindo o
   `[TEX_DESC]` inalcançável. É o que decide entre descritor malformado e
   endereço errado — a alternativa que §3 deixou aberta.
2. **Dump do IB** para conferir `CB_COLOR0_BASE` e vizinhos. O trace do TITAN
   regmap avisa dezenas de vezes que registradores de contexto caem em slots
   compartilhados ("Clobbers ONLY if the driver writes 0x…"), e entre os
   destinos aparecem `0x316`, `0x319` e `0x31a`, na faixa dos `CB_COLOR0_*`.
   Se a base do color buffer for escrita no slot errado, o draw escreve em
   endereço errado — o que casa com (13) e com (6).

Knobs já medidos e sem efeito, para não serem repetidos: `DESCGFX` 10/11,
`TEXIT256`, `RADV_DEBUG=nodcc`, `nofastclears`, `nodcc,nofastclears`.

Compute não foi tocado nesta investigação: as mudanças ficaram no harness
`quasar/tools/vk-triangle-offscreen.c`, e nada do ICD ou do Quasar mudou.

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
[`recovered-20260922/0001-xclipse940-quasar-as-tested.patch`](../radv-integration/mesa-26.3-devel/recovered-20260922/0001-xclipse940-quasar-as-tested.patch).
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
  [`recovered-20260922/`](../radv-integration/mesa-26.3-devel/recovered-20260922/).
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
[`2026-09-22-p62-graphics-capture-01/RESULTS.md`](../../data/devices/SM-S926B/2026-09-22-p62-graphics-capture-01/RESULTS.md).
