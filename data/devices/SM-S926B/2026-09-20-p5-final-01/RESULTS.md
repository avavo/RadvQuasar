# P5 fechado: compute consolidado no SM-S926B

Data: 2026-09-20  
Alvo: SM-S926B / Xclipse 940 / Android 16, sem root  
Mesa: `26.3.0-devel` em `e1f3f372c4a661cd0e71a0cdafc4d469d56ecf35`  
ICD: `D70CC3F3F0536A9107C5062160673A1518FBD49321FC274DACB2A80F1AC61E1E`

## Resultado

O P5 atingiu o critério de saída para começar Graphics: o caminho compute
básico está consolidado, o allocator participa de kernels reais, a ALU
principal e o subconjunto prático de SSBO/descriptors executam pelo RADV, e os
limites restantes estão recusados e classificados sem alegar suporte de
hardware inexistente.

Matriz nova, sempre comparando Quasar com ACO no mesmo SPIR-V e no mesmo ICD:

```text
p6_device_matrix pass=15 unsupported=0 fail=0
```

Regressão completa do P5:

```text
abi_device_matrix pass=9 unsupported=3 fail=0
```

Todos os casos executados terminaram com `wrong=0` e
`guard_violations=0`. As três entradas `UNSUPPORTED` da regressão são as
recusas wave32 já esperadas, não falhas novas.

## O que foi fechado nesta rodada

- VOP1 `v_not_b32`: NIR `inot` → XIR → allocator → encoder → GPU.
- VOPC `v_cmp_lt_u32` e VOP2 `v_cndmask_b32`: VCC passou a ser estado
  predicado explícito. O teste alterna lanes verdadeiras e falsas, portanto
  cobre ambos os braços do select.
- O digest estrutural agora inclui `.alu` e `.src2`; programas distintos não
  colidem por esses campos na identidade de cache.
- Binding esparso corrigido: `{0,2}` preserva o slot físico 2, em vez de
  compactar silenciosamente para o slot 1. O shader de NOT lê binding 0 e
  escreve binding 2 com o binding 1 ausente do NIR.
- `TGID.x`: ACO mediu o id em `s3` com três user SGPRs; Quasar o copia antes
  de o prólogo de descriptors sobrescrever `s[0:3]`. O gate aceita somente
  esse ABI medido.
- Grid `8×1×1`, workgroup local `64×1×1`: cada workgroup escreveu
  `c[gl_WorkGroupID.x] = gl_WorkGroupID.x + 1`, produzindo exatamente `1..8`.
  Quasar lançou `RSRC2=0x00000086`; ACO lançou o mesmo campo e produziu a
  mesma saída.

O word Quasar da cópia é `0x7e000203` (`v_mov_b32 v0, s3`). O ACO mostrou
`0xbe800003` no prólogo e `RSRC2=0x00000086`, evidência independente da
localização e do enable de TGID.x.

## Matriz final de compute

`PASS` abaixo significa execução real neste S926B. `UNSUPPORTED` descreve o
backend Quasar atual; não afirma que o hardware seja incapaz.

| Frente | Estado | Escopo exato |
| --- | --- | --- |
| ALU | **PASS** | add, sub, and, or, xor, not, shl, lshr, ashr, umin, umax, compare unsigned `<`, b2i32 e select; mul variável continua UNSUPPORTED |
| Register allocation | **PASS** | lifetimes/reuso, operandos em VGPRs distintos, 3–4 VGPRs e múltiplos loads/ALUs; spill UNSUPPORTED |
| SSBO | **PASS** | u32 escalar, múltiplos loads, stores, offsets estáticos e endereço calculado; três bindings provados |
| UBO | **UNSUPPORTED** | frontend não aceita descriptor/load UBO; hardware não avaliado |
| Descriptors | **PASS** | set 0, bindings 0–2, slot 2 e buraco `{0,2}`; arrays, indexing não constante, outros sets e dynamic descriptor offsets UNSUPPORTED/NOT TESTED |
| CFG | **UNSUPPORTED** | um bloco; compare/select é predicação, não branch; sem branch/phi/loop e sem liveness sobre CFG |
| Workgroups | **PASS** | local X 1–1024, local `8×8×1` empacotado, TGID.x e grid de 8 workgroups; TGID.y/z e local Z UNSUPPORTED |
| LDS | **UNSUPPORTED** | sem XIR/emitter; capacidade do hardware NOT TESTED |
| Barriers | **UNSUPPORTED** | sem XIR/emitter; capacidade do hardware NOT TESTED |
| Atomics | **UNSUPPORTED** | sem XIR/emitter; capacidade do hardware NOT TESTED |
| Images | **UNSUPPORTED** | descriptors e instruções de imagem ausentes; capacidade do hardware NOT TESTED |
| Samplers | **UNSUPPORTED** | descriptors e instruções de textura ausentes; capacidade do hardware NOT TESTED |

Também continuam `UNSUPPORTED`: wave32, spill, 64 bits, vetores genéricos,
conversões genéricas, vários predicados VCC simultâneos e `mul` variável VOP3.
Constantes fora do subconjunto executado permanecem `NOT TESTED` mesmo quando
o campo de encoding comporta o valor.

## Regressão exigida

- P5 original: `pass=9 unsupported=3 fail=0`.
- `8×8×1`: PASS, `exec_size=92`, `RSRC3=0x80000030`.
- `A+B+1`: PASS, 3 VGPRs, 3 recursos.
- `2A+2B+1`: PASS, 4 VGPRs, 3 recursos.
- ALU principal: 12 casos adicionais PASS, incluindo VOP1 e VCC.
- TGID.x/multi-workgroup: PASS, 8/8 saídas e guards intactos.
- ACO control: PASS no mesmo ICD.
- Cache: protocolo novo de cinco passos passou com `codegen=3`; ACO quente
  retornou `compiler=aco`, Quasar com entrada ACO compilou/instalou
  `compiler=quasar`, Quasar quente retornou sua própria entrada e o ACO final
  voltou à entrada ACO. Todas as cinco execuções tiveram `wrong=0` e guards 0.
- Host: XIR 26/16, ISA 32/13, multi 25/55, config 79/26, allocator 8/2,
  formatos 3/3; todos PASS.

## Evidência

- `tgid-quasar.log`: instalação Quasar, programa, config, submit e readback.
- `tgid-aco.log`: words/config ACO e readback de controle.
- pares `not-{quasar,aco}.log`, `compare-{quasar,aco}.log` e
  `select-{quasar,aco}.log`: provas diretas das três novas formas e words ACO
  finais; o NOT puro contém `0x7e026f01` nos dois compiladores.
- `p6-matrix.log`: matriz consolidada de 15 casos.
- `p5-regression.log`: regressão anterior completa.
- `cache-step{1..5}-*.log`: separação bidirecional ACO↔Quasar com cache novo.
- `host-tests.log`: suítes host em build novo.

## Referências externas auditadas

Os clones foram atualizados antes do fechamento. `JimVulkan/radv-xclipse`
continua em `b14b8774b8b139a6f11f0948e499ab8cef663d14`; é a origem auditada do
port de plataforma/winsys, não uma fonte de encoding 940 pronto.
`mxxme-dev/radv-xclipse-patches` continua em
`d1b295e8c61c013c454e8015983a1d6b6df82bf2`; as alterações recentes são de
workflow/build e não acrescentam ISA, TGID, CFG ou recursos reutilizáveis para
este fechamento. O relatório GPUInfo continua útil para identidade
`0x144D/0x73A0/fam147`, não como prova de execução Xclipse 940 nativa. Por
isso os novos encodings e o ABI TGID vieram do ACO executado no próprio
S926B, e a base permaneceu o snapshot oficial Mesa exato registrado acima.

## Reprodução resumida

```powershell
quasar\scripts\build-isa-xir-host.ps1 -OutputDirectory <fresh>
```

Recompile o ICD a partir do commit Mesa e do patch listados acima, compile
`vk-compute-live.c` com NDK r29 para `aarch64-linux-android34`, gere os SPIR-V
com glslang 16.6.0 e então:

```sh
sh quasar/scripts/test-p6-device.sh /data/local/tmp/quasar-p6c-20260920-01 \
  RQCWC05E23D adb
sh quasar/scripts/test-abi-device.sh /data/local/tmp/quasar-p6c-20260920-01 \
  RQCWC05E23D adb
```

## Decisão de fase

Compute não será expandido indefinidamente antes de Graphics. P6 deve começar
pelo primeiro triângulo mantendo este conjunto como regressão. CFG, UBO,
LDS/barriers, atomics e images/samplers são limites conhecidos e isolados;
deixam de ser pré-condição para iniciar o bring-up gráfico, mas continuam
gates antes de qualquer alegação de driver Vulkan geral ou CTS amplo.
