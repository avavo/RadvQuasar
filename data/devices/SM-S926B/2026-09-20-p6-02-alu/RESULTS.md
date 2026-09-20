# ALU inteira: nove operações com encoding lido do próprio SM-S926B

Data: 2026-09-20. Aparelho: SM-S926B, Android 16, firmware `S926BXXSHDZH3`,
SoC `s5e9945`, serial `RQCWC05E23D`. Sem root.

Base Mesa: `e1f3f372c4a661cd0e71a0cdafc4d469d56ecf35`, `VERSION=26.3.0-devel`.
ICD SHA-256 `F419DB5ADF0DC13BAD8AFC34138A008AA4FD7E09AB5552F05B091F264E295FA5`.

## Como os encodings foram obtidos

Nenhum opcode foi inferido de AMD discreta nem do Xclipse 920. O procedimento
foi, para cada operação: um shader GLSL mínimo `C[i] = op(A[i], B[i])`,
compilado pelo **ACO no mesmo ICD, neste aparelho**, com
`RADV_QUASAR_DUMP_ACO=1` imprimindo as palavras executáveis, e os campos de
operando lidos dessas palavras.

Todas as operações binárias saíram na mesma moldura, mudando só uma palavra:

```
... bf8903f7  <OP>  e0680000 80400100 bfb00000
                ↑
        a única palavra que difere
```

VOP2 tem o opcode em bits[30:25], `vdst` em [24:17], `vsrc1` em [16:9] e
`src0` em [8:0]:

| Op | Palavra ACO | Opcode | Instrução |
| --- | --- | --- | --- |
| sub | `4c020501` | `0x26` | `v_sub_nc_u32` |
| and | `36020501` | `0x1b` | `v_and_b32` |
| or | `38020501` | `0x1c` | `v_or_b32` |
| xor | `3a020501` | `0x1d` | `v_xor_b32` |
| min | `26020501` | `0x13` | `v_min_u32` |
| max | `28020501` | `0x14` | `v_max_u32` |
| shl | `30040302` | `0x18` | `v_lshlrev_b32` |
| lshr | `32040302` | `0x19` | `v_lshrrev_b32` |
| ashr | `34040302` | `0x1a` | `v_ashrrev_i32` |

Arquivo: [aco-encodings.log](aco-encodings.log).

**Validação cruzada:** `v_lshrrev_b32` = `0x19` é exatamente o opcode que a
extração de IDs empacotados já executa desde o trabalho de `8×8×1`. Duas
leituras independentes de campos concordando é a evidência de que a decodifi‑
cação está correta, não só plausível.

**Os shifts são as formas reversas.** Em `v_lshlrev_b32` o *shift amount* vai
em `src0` e o valor deslocado em `vsrc1` — o inverso da intuição vinda do add.
Trocar a ordem daria resultado errado silenciosamente, então o encoder faz a
troca explicitamente (`vop2_opcode()` devolve um flag `reversed`) em vez de
assumir simetria.

## PROVADO NO S926B

Nove operações, cada uma com controle ACO do **mesmo SPIR-V no mesmo ICD**, e
a matriz falha o caso se as duas saídas divergirem:

```
p6_device_matrix pass=11 unsupported=0 fail=0
```

| Caso | XIR | VGPRs | Quasar vs ACO |
| --- | --- | ---: | --- |
| `sub` | 7 instr, 5 valores, 2 loads | 3 | idêntico |
| `and` | 7 instr, 5 valores, 2 loads | 3 | idêntico |
| `or` | 7 instr, 5 valores, 2 loads | 3 | idêntico |
| `xor` | 7 instr, 5 valores, 2 loads | 3 | idêntico |
| `min` | 7 instr, 5 valores, 2 loads | 3 | idêntico |
| `max` | 7 instr, 5 valores, 2 loads | 3 | idêntico |
| `shl` | 7 instr, 5 valores, 2 loads | 3 | idêntico |
| `lshr` | 7 instr, 5 valores, 2 loads | 3 | idêntico |
| `ashr` | 7 instr, 5 valores, 2 loads | 3 | idêntico |

Mais os dois casos de pressão de registradores já provados (3 e 4 VGPRs).
Todos com `wrong=0 guard_violations=0`, `program_installed=1`,
`aco_compiled=0`.

Conferência à mão do `sub`: `A[0]=0x1000`, `B[0]=0x20000`, e
`0x1000 − 0x20000 = 0xFFFE1000`, que é o `out_first` observado — wraparound
unsigned correto.

Arquivo: [alu.log](alu.log).

## `isub` não existe no NIR

O NIR não emite `nir_op_isub`: `a - b` chega como `iadd(a, ineg(b))`,
confirmado pelo dump de NIR deste aparelho. O ACO funde esse par de volta num
único `v_sub_nc_u32`, e o frontend passou a fazer o mesmo — a negação é
registrada e consumida pelo add seguinte, sem emitir instrução própria. Uma
negação usada em qualquer outro lugar é recusada com motivo nomeado, não
descartada em silêncio.

Esse foi o único caso dos nove que falhou na primeira passada, e falhou
**fechado** (`-ENOTSUP`, `program_installed=0`), não com resultado errado.

## Constantes não são dobradas nestas operações

Nenhuma forma com constante inline foi dumpada para o grupo VOP2, então um
operando literal é materializado em registrador com `v_mov_b32` antes da
operação. Custa uma instrução, mas mantém a operação no encoding que foi de
fato observado, em vez de inventar uma forma literal para ela.

## Sem regressão

- Matriz P5: `abi_device_matrix pass=9 unsupported=3 fail=0`, `exec_size` e
  `RSRC3` idênticos ([matrix.log](matrix.log)).
- Host: `xir_prog 26/16`, `isa 32/13`, `xirp_multi 25/55`, `config 78/24`,
  `xirp_ra 8/2`, com `golden_equivalence=1`.

## Um erro de método registrado

Numa passada intermediária, oito operações apareceram como PASS contra um ICD
**desatualizado**: o `adb push` estava falhando porque `MSYS_NO_PATHCONV=1`
também corrompe o caminho local, e o erro estava sendo silenciado com
`2>/dev/null`. Os resultados só foram aceitos depois de comparar o SHA-256 do
ICD local com o do aparelho. Todos os números acima são de um ICD com hash
conferido nos dois lados.

## NÃO TESTADO nesta rodada

- `not` (VOP1 `v_not_b32`, op `0x37`), `mul` (VOP3 `v_mul_lo_u32`, op `0x32c`),
  e `compare`+`select` (VOPC `v_cmp_lt_u32` `0x49` mais VOP2
  `v_cndmask_b32` `0x01`). Os três encodings **já foram dumpados e
  decodificados** deste aparelho, mas nenhum foi implementado nem executado
  pelo Quasar: são formas de instrução novas (operando único, duas palavras,
  e uso de VCC) e não caberiam nesta sessão com validação honesta.
- Constantes fora de `{1,2}` no add imediato.
- 64 bits, vetores, conversões.
