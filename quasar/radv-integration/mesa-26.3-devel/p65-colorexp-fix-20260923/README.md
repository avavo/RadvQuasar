# P6.5 — causa do bloqueio de cor encontrada e corrigida (2026-09-23)

> **Correção (P6.9f, 2026-09-27, SM-S721B):** os bits 20+21 do EXP **não**
> consertavam o export de cor. O 940 só lia o primeiro VGPR de um export 16-bit
> empacotado; os bits forçavam B=0/A=1, o que por acaso é o vermelho constante
> do triângulo. Com `const4.frag` (0.25/0.5/0.75/1.0) o resultado era
> `40 80 00 ff` em vez de `40 80 bf ff`. A correção real é exportar 4×f32 sem
> empacotar (patches 0012 e 0013); desde 0013 o padrão de
> `RADV_XCLIPSE_COLOREXP_BITS` é 0, porque o bit 20 forçava alfa 1.0 em
> uploads e clears. Ver
> [`p69f-01/RESULTS.md`](../../../../data/devices/SM-S721B/2026-09-27-p69f-01/RESULTS.md)
> e [`p70-level1/RESULTS.md`](../../../../data/devices/SM-S721B/2026-09-28-p70-level1/RESULTS.md).
> O texto abaixo é o registro da sessão P6.5.

## O que este patch faz

`0003-p65-colorexp-fix.patch` aplica sobre `0001-xclipse940-quasar.patch` +
[`p63-in-progress-20260922/0002-p63-ctxinit940-BREAKTHROUGH.patch`](../p63-in-progress-20260922/0002-p63-ctxinit940-BREAKTHROUGH.patch)
(nessa ordem, num checkout limpo do commit base
`e1f3f372c4a661cd0e71a0cdafc4d469d56ecf35` — `radv_xclipse_ctxinit_940.h`
precisa ser copiado manualmente de `p63-in-progress-20260922/`, não vem em
nenhum patch). Dois arquivos:

- `src/amd/compiler/aco_assembler.cpp`: a correção real. Um novo campo de 24
  bits do dword de controle do EXP (bits 20+21), até agora nunca escrito
  pelo ACO em nenhum caminho de código, é setado por padrão para *todo*
  export de cor MRT0-7 neste fork. Não é opt-in atrás de detecção de chip —
  esse compilador só é usado para o Xclipse 940, então o default é ligado;
  `RADV_XCLIPSE_COLOREXP_BITS` sobrescreve para depuração (`0` desliga).
- `src/amd/vulkan/radv_cmd_buffer.c`: um bloco de diagnóstico
  (`RADV_LOGI("[P65_DIAG] ...")`, só leitura, gated a `AC_XCLIPSE_940`)
  dentro de `radv_emit_fragment_output_state()`, que imprime o estado do
  cache `tracked_regs`, o resultado do remap Titan e os dwords realmente
  emitidos. Foi o que permitiu provar, ao vivo no aparelho, que o par
  `(SPI_SHADER_Z_FORMAT, SPI_SHADER_COL_FORMAT)` sempre esteve sendo emitido
  corretamente — mantido porque é barato e útil para a próxima investigação.

## O que estava errado (e o que o P6.4 tinha entendido errado)

O P6.4 concluiu "`SPI_SHADER_COL_FORMAT` ausente da IB real". **Essa
conclusão estava errada**, não por raciocínio ruim, mas porque
`decode-pm4.py` converte o offset físico de cada pacote direto para um nome
de registro via `sid.h`/`amdgfxregs.h`, **sem aplicar o remap Xclipse
Titan/MGFX2** (`ac_titan_regmap.h`). Neste chip o par físico realmente
ocupa os dwords `0x194`/`0x195` (remapeados de `0x1c4`/`0x1c5`), e
`0x194`/`0x195` no espaço de nomes *original* GFX10_3 correspondem a outro
registro (`SPI_PS_INPUT_CNTL_3`/`_4`). O P6.4 procurou pelo nome certo no
lugar errado e concluiu ausência onde havia presença.

Instrumentado `radv_emit_fragment_output_state()` ao vivo
(`[P65_DIAG]`, ver acima) e comparada a IB capturada byte a byte com o
`decode-pm4-raw-offsets.py` (novo, `quasar/scripts/`, decodifica por offset
bruto sem resolver nomes — exatamente para não repetir esse erro):

```
want_z=0x00000000 want_col=0x00000004 saved_z=0 saved_col=0 packed=0
titan_active=1 titan_level=10 remap_dw_z=0x194 remap_dw_col=0x195
dwords emitidos: c0016900 0000037b 0000000f c0026900 00000194 00000000 00000004
```

O par `(Z=0, COL=4=FP16_ABGR)` **sempre esteve presente**, no endereço
físico remapeado certo — confirmado contra a mesma vizinhança na IB stock
capturada (`data/devices/SM-S926B/.../raw/stock-ib/stockib-0004.txt`, draw
real, dword 713): `0x194=0x0`, `0x195=0x4`, byte a byte idêntico.

## A causa real: cinco bits reservados no dword de controle do EXP

Com `SPI_SHADER_COL_FORMAT` provado correto, o próximo estado divergente
(conforme o protocolo pedia: não ficar preso no registro já provado) foi o
**dword de controle da própria instrução EXP** do color export, decodificado
byte a byte do BO do shader capturado
(`quasar/scripts/decode-exp-instructions.py`, novo — ground truth é
`aco_assembler.cpp:emit_exp_instruction`, não a documentação pública de ISA
RDNA, que marca essa faixa de bits como reservada):

| | Stock (MRT0, dest=0 mask=1111 done=1) | Quasar/ACO (antes) |
| --- | --- | --- |
| dword de controle | `f8b2180f` | `f800080f` |
| bits que diferem | 12, 17, **20**, **21**, 23 | (nenhum desses setado) |

Isolado um bit de cada vez no aparelho (knob `RADV_XCLIPSE_COLOREXP_BITS`,
bitmask em hex, leitura via `QUASAR_DUMP_IMAGE` — mapeamento CPU ao vivo da
imagem, não o caminho de readback via cópia):

| Máscara | Resultado | Classificação |
| --- | --- | --- |
| bit 12 sozinho | idêntico ao baseline (`ff00ff00`) | sem efeito |
| bit 17 sozinho | idêntico ao baseline | sem efeito |
| bit 21 sozinho | idêntico ao baseline | sem efeito |
| bit 23 sozinho | padrão diferente e pior (`00020000`, cobertura maior) | prejudicial, descartado |
| **bit 20 sozinho** | `ff000000` — **R,G,B corretos**, determinístico 5/5; só falta alfa | causal, parcial |
| **bit 20 + bit 21** | `ff0000ff` dentro do triângulo (1152 px esperados) / `000000ff` fora (2944 px esperados) — **byte a byte igual ao stock**, determinístico 5/5 | **PROVEN** |
| bit 20 + bit 23 | quebrado (`00020000`, cobertura maior) | prejudicial, descartado |

Bit 20+21 juntos são a correção. Bits 12/17/21(sozinho)/23 foram testados e
descartados — não repetir sem evidência nova, conforme a regra do protocolo.

## Correção ao registro do P6.3: o teste do bit 19 nunca rodou de verdade

Instrumentação nova revelou algo que muda a leitura do achado do P6.3 sobre
o bit 19 do export de posição: este chip reporta `ctx.gfx_level=GFX10_3`
(valor numérico `13`) para o ACO/RADV, mesmo com núcleo de shader GFX11. O
hack do bit 19 (`RADV_XCLIPSE_POSEXP_BIT19`) está condicionado a
`ctx.gfx_level >= GFX11` — condição que **nunca é verdadeira** neste chip.
Ou seja: o teste "sem efeito" do P6.3 não é evidência de que o bit 19 seja
irrelevante — é evidência de que aquele código nunca executou, ponto.
Isso não muda a classificação do bit 19 em si (continua não testado de
verdade, não "descartado"), mas explica por que "nunca é setado em nenhum
caminho de código" (citação do P6.3) é literalmente verdade e ao mesmo tempo
não prova nada sobre o efeito do bit. O knob novo deste patch
(`xclipse_colorexp_bits_mask()`) **não tem guarda de `gfx_level`**, para não
repetir esse erro.

## O que ainda falta para `first_triangle=PASS`

A cor está **provada correta**: com o fix, `QUASAR_DUMP_IMAGE` (leitura ao
vivo via `vkMapMemory` direto da imagem) mostra exatamente dois valores —
`000000ff` fora do triângulo e `ff0000ff` dentro — em 5/5 execuções, com
`other=0` (nenhum pixel tocado tem cor errada). Isso fecha definitivamente a
investigação de color export que o P6.4/P6.5 abriram.

Mas `framebuffer_readback` (o buffer final, obtido via
`vkCmdCopyImageToBuffer` — o caminho de meta-copy do RADV, que lê a imagem
por descritor) continua reportando `wrong_pixels=4096`, todo zero. Isso
**bate exatamente** com um achado já documentado, separado e anterior a todo
este trabalho: [`graphics-evidence.md` seção 1](../../../docs/graphics-evidence.md#0-onde-o-triângulo-morre-medido),
"ler uma imagem por descritor retorna zeros neste aparelho". Não é o mesmo
mecanismo (aquele é sobre *leitura* de textura via descritor/`image_load`;
este P6.5 corrigiu o *export* de cor do pixel shader) — é um segundo bloqueio
pré-existente, não reaberto nem investigado aqui. Ponto de retomada real e
não mais especulativo para o próximo marco.

## Evidência bruta

Em [`data/devices/SM-S926B/2026-09-22-p62-graphics-capture-01/raw/p65/`](../../../../data/devices/SM-S926B/2026-09-22-p62-graphics-capture-01/raw/p65/):
IB e shader binário do Quasar antes (`quasar-before-*`) e depois
(`quasar-fixed-*`) do fix, decodificados três formas (texto bruto,
`decode-pm4.py` com nomes — lembrete: nomes de registradores remapeados são
enganosos nesse output — e `decode-pm4-raw-offsets.py`/
`decode-exp-instructions.py` sem resolução de nome), mais os mesmos decodes
da IB/shader stock para comparação direta.

## Regressão

Compute P5.2 (`vk_live8.comp`/`live8_64.spv`, modo `live8`): `wrong=0` em
10/10 execuções com o binário final (3 antes de promover o knob a default +
7 depois). Uma execução (de dez) terminou com um abort de cleanup
intermitente (`tagged pointer... truncated`) *depois* de já ter impresso
`wrong=0`/`PASS` — reproduzido também sem nenhuma mudança de código
(baseline puro), então é instabilidade pré-existente do ambiente, não
causada por este patch (estruturalmente impossível de qualquer forma: a
mudança só existe dentro de `emit_exp_instruction`, que não roda para
shaders de compute).

Controle stock: `fs_invocations=1152 red_pixels=1152 black_pixels=2944
wrong_pixels=0 first_triangle=PASS`, sem mudança.
