# P6 — o allocator sai do host: múltiplos valores vivos no Xclipse 940

Data: 2026-09-20. Aparelho: SM-S926B, Android 16, firmware `S926BXXSHDZH3`,
SoC `s5e9945`, serial `RQCWC05E23D`. Execução sem root.

Base Mesa: snapshot oficial `e1f3f372c4a661cd0e71a0cdafc4d469d56ecf35`,
`VERSION=26.3.0-devel`. Não existe tag `26.3.0` publicada; o commit é a
identidade da base.

## O diagnóstico (T8) que mudou o plano

O allocator entregue no P5 estava correto e tinha teste de host, mas **era
inalcançável na prática**. Frontend e encoder eram ambos pipelines de forma
fixa:

- `sgpu_nir_lower_explicit` percorria o NIR apenas para gravar fatos em
  variáveis escalares (`bool have_load, have_store, have_add`) e remontava um
  programa de forma fixa no final;
- `encode_ssbo` achatava o programa em um `struct plan` com um slot por papel
  e emitia a partir desses slots, sob a gramática escrita no próprio
  comentário: `source [SCALE] [LOAD_SSBO] [ADD] STORE_SSBO END`.

Nenhum shader conseguia entregar ao allocator mais que um punhado de valores,
porque nenhum dos dois estágios conseguia expressá-los. Portanto o próximo
passo não era "adicionar opcodes de ALU" — era tornar os dois estágios
sequenciais.

Os dois agora emitem instrução a instrução. As esperas passaram a ser
derivadas em vez de colocadas à mão: `s_waitcnt lgkmcnt(0)` antes do primeiro
acesso a buffer, `s_waitcnt vmcnt(0)` antes da primeira leitura de um valor
ainda em voo.

A tabela completa de aceitação/rejeição do NIR está em
[quasar/docs/nir-acceptance.md](../../../../quasar/docs/nir-acceptance.md).

## PROVADO NO S926B

### Múltiplos valores vivos, múltiplos recursos, aritmética registrador+registrador

| Caso | XIR | VGPRs | SGPRs | `exec_size` | Resultado |
| --- | --- | ---: | ---: | ---: | --- |
| `C[i] = A[i] + B[i] + 1` | 8 instr, 6 valores, 2 loads, 2 adds, 3 recursos | 3 | 12 | 92 | 64/64 correto |
| `C[i] = 2A[i] + 2B[i] + 1` | 10 instr, 8 valores, 2 loads, 4 adds, 3 recursos | 4 | 12 | 100 | 64/64 correto |

Ambos com `wrong=0 guard_violations=0`, `program_installed=1`,
`aco_compiled=0`.

Nos dois casos o ACO compilou o **mesmo SPIR-V no mesmo ICD** e produziu
saída idêntica palavra por palavra:

```
live3  Quasar out_first=00021001 out_last=000215e9
live3  ACO    out_first=00021001 out_last=000215e9
live4  Quasar out_first=00042001 out_last=00042bd1
live4  ACO    out_first=00042001 out_last=00042bd1
```

Conferência independente à mão: `A[0]=0x1000`, `B[0]=0x20000`, logo
`A+B+1 = 0x21001` e `2A+2B+1 = 0x42001`. O ACO é **controle**, nunca
substituto: a matriz falha o caso se o Quasar não instalar, se o ACO não
passar, ou se as duas saídas divergirem.

O que cada número prova:

- `num_vgprs` **3 e depois 4**, derivado da alocação e não de um perfil. O
  primeiro kernel usava 2 e esse valor estava fixo no P4.
- `num_sgprs=12` para três slots de descriptor (`s0..s11`), derivado de
  `4·(slots−1)+3`.
- **Slot 2 de descriptor executado** (`s[8:11]`). Antes o limite era 2 slots.
- **`v_add_nc_u32` com dois VGPRs distintos executado.** O opcode já tinha
  rodado com constante inline e com `src0 == src1` (a duplicação de endereço);
  dois registradores diferentes é a generalização do campo de operando.
- Quatro valores vivos simultaneamente em `live4`: no ponto em que `q` é
  calculado, estão vivos o endereço em bytes, `x`, `y` e `p`.

Arquivo: [allocator.log](allocator.log) · [alu.log](alu.log).

### Sem regressão

A matriz P5 completa continua igual com o compilador P6, e com `exec_size` e
`RSRC3` idênticos em todos os casos — ou seja, os programas provados
continuam byte a byte os mesmos apesar de o encoder ter sido reescrito:

```
abi_device_matrix pass=9 unsupported=3 fail=0
```

Arquivo: [matrix.log](matrix.log).

Host: `xir_prog 26/16`, `isa 32/13`, `xirp_multi 25/55`, `config 78/24`,
`xirp_ra 8/2` — todos com `golden_equivalence=1` onde aplicável, e
`spill=UNSUPPORTED address_fixed_v1=0`.

## Uma mudança de expectativa de teste, declarada

Um teste negativo do host — "store lê o valor pré-ADD" — passou a ser
positivo. Ele não registrava um limite do hardware: registrava a exigência da
gramática antiga de uma única cadeia linear. `B[i] = A[i]` com um ADD morto é
um programa legítimo. O caso virou positivo e foi substituído por um negativo
real: um store que lê um valor que nenhuma instrução define, que o allocator
recusa por violação de SSA.

## Um FAIL que era do harness, não do aparelho

A primeira execução de `live4` reportou `wrong=64`. O aparelho estava certo:
o harness comparava contra `A+B+1` enquanto o shader calcula `2A+2B+1`, e a
saída `0x42001` conferia com a fórmula correta. O harness passou a receber a
fórmula esperada como argumento em vez de assumi-la. Registrado aqui porque a
política do P6 distingue bug de limitação, e este foi um bug de teste.

## NOT TESTED (não executado, não "não suportado")

- ALU além de add: `isub`, `and`, `or`, `xor`, `not`, `min`/`max`, comparações,
  select. Nada indica que o hardware não faça; falta o encoding medido neste
  aparelho. O procedimento é conhecido e foi o mesmo usado para os ids
  empacotados: dump do binário ACO desta peça, leitura dos campos de operando,
  emissão e execução.
- Constantes fora de `{1, 2}` no add imediato. O campo inline codifica 0..64,
  mas largura de campo não é evidência de execução.
- 64 bits, vetores, conversões.
- UBO, descriptor indexing, offsets dinâmicos de descriptor.
- LDS/shared, barriers, atomics.
- Images e samplers.
- Slot 3 de descriptor (`s[12:15]`): encodável, não executado.

## UNSUPPORTED (limite com motivo concreto)

- Controle de fluxo. O XIR não tem branch nem phi, e o allocator calcula live
  range sobre um índice linear de instrução, o que só faz sentido dentro de um
  bloco. É trabalho novo, não um quase-acerto.
- Workgroup IDs e grids com mais de um workgroup. `RSRC2` tem
  `TGID_X/Y/Z_EN`, mas não foi medido neste aparelho em qual SGPR o id
  aparece. Um grid maior faria todos os workgroups calcularem o mesmo
  endereço, então falha fechado.
- Z de workgroup (`TIDIG_COMP_CNT=2`): entrega nunca medida.
- Y fora de `8×8`: só essa compactação foi medida.
- wave32.
- Spill de registrador: recusado explicitamente, nunca aproximado.

## Ainda NÃO PROVADO

- Que `MEM_ORDERED=0` e `IMAGE_OP=1` sejam *necessários*. Segue valendo o
  registrado em 2026-09-20-radv-quasar-abi-01: o ACO roda o mesmo shader com
  o oposto e também acerta.

## Hashes

| Item | SHA-256 |
| --- | --- |
| `libvulkan_radeon.so` (ICD P6) | `29820265E5DBD267BF2B13C3A2AC285FDBE2BAA35877BCC94D22139DE1EE819C` |

Base: `e1f3f372c4a661cd0e71a0cdafc4d469d56ecf35` (Mesa `26.3.0-devel`),
patch `quasar/radv-integration/mesa-26.3-devel/0001-xclipse940-quasar.patch`,
NDK r29, `aarch64-linux-android34`.

## Reproduzir

```
# host
quasar\scripts\build-isa-xir-host.ps1 -OutputDirectory <fresh>

# ICD
quasar\scripts\build-jim-radv-reference.ps1 -SourceDirectory <e1f3f372 + patch> ...

# shaders
glslangValidator -V --target-env vulkan1.1 -S comp quasar/tests/vk_live3.comp -o spv/live3_64.spv
glslangValidator -V --target-env vulkan1.1 -S comp quasar/tests/vk_live4.comp -o spv/live4_64.spv

# aparelho
adb push libvulkan_radeon.so <dir>/icd.so
adb push vkl spv <dir>/
sh quasar/scripts/test-p6-device.sh  <dir> RQCWC05E23D adb
sh quasar/scripts/test-abi-device.sh <p5-dir> RQCWC05E23D adb
```

## Próximo gargalo real

Encoding de ALU medido neste aparelho, um opcode por vez. A estrutura deixou
de ser o limite: o frontend, o XIR, o allocator e o encoder já carregam uma
lista de instruções arbitrária, e `live4` provou isso com 4 VGPRs e 10
instruções. O que falta para `isub`/`and`/`or`/`xor`/compare/select são os
campos de operando lidos do próprio SM-S926B.

Depois disso, em ordem: workgroup IDs (medir em qual SGPR o id chega),
controle de fluxo (branch no XIR e live range sobre CFG), e então LDS/barriers.
