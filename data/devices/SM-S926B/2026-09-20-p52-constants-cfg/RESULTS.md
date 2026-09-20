# Constantes varridas e controle de fluxo que o NIR achata

Data: 2026-09-20. SM-S926B, Android 16, `S926BXXSHDZH3`, SoC `s5e9945`,
serial `RQCWC05E23D`, sem root. Base Mesa `26.3.0-devel`
`e1f3f372c4a661cd0e71a0cdafc4d469d56ecf35`.

Matriz: **`p6_device_matrix pass=35 unsupported=2 fail=0`**.
Regressão P5: `abi_device_matrix pass=9 unsupported=3 fail=0`.

---

## Uma correção de avaliação, registrada antes de tudo

A conclusão do fechamento anterior — "CFG bloqueia a maior parte de código
real" — estava **pessimista demais**, e isso só apareceu porque foi medido em
vez de presumido.

O NIR do RADV **achata `if/else` em `bcsel` e desenrola loops de contagem
constante** antes de chegar ao Quasar. Um `if/else` que produz um valor não
tem bloco nenhum quando o backend o recebe. A fronteira real é mais estreita e
mais precisa do que foi afirmado:

| Forma no GLSL | O que o NIR entrega | Quasar |
| --- | --- | --- |
| `if/else` produzindo um valor | `ult` + `bcsel`, um bloco | **PROVEN** |
| `if` aninhado produzindo um valor | dois `bcsel`, um bloco | **PROVEN** |
| `for` com trip count constante | desenrolado, um bloco | **PROVEN** |
| `if/else` com **store** em cada ramo | múltiplos blocos | UNSUPPORTED |
| `for` com trip count **variável** | múltiplos blocos | UNSUPPORTED |

O que exige CFG de verdade é: **efeito colateral condicional** e **laço de
contagem variável**. Não "if" em geral.

---

## PROVADO NO S926B

### Varredura de constantes do add imediato

O domínio era `{1}`, mais `{2}` sobre um load no byte 0 — e essas duas
restrições estavam **acopladas por acidente**, porque eram os operandos que
haviam rodado juntos.

Uma varredura ACO neste aparelho (k = 0..100, um shader por valor) mostrou o
padrão real:

```
k=1    4a020281          inline 0x80+k, uma palavra
k=2    4a020282
k=3    4a020283
k=4    4a020284
k=16   4a020290
k=63   4a0202bf
k=64   4a0202c0          limite do campo inline
k=65   4a0202ff 00000041 src0=255 + DWORD literal
k=100  4a0202ff 00000064
k=0    (nada emitido)    identidade, dobrada pelo compilador
```

As 16 constantes foram então executadas pelo Quasar, todas batendo com o ACO:
`k = 0, 1, 2, 3, 4, 7, 8, 15, 16, 31, 32, 48, 63, 64, 65, 100`.

Três consequências:

- `imm 1..64` usa **exatamente o word que o encoder já emitia** — só o domínio
  estava restrito. Nenhum encoding novo foi necessário para essa faixa.
- `imm ≥ 65` precisou da forma de duas palavras (`src0=255` + literal), agora
  implementada atrás de `add_literal`.
- `imm 0` é a identidade e é **dobrada no frontend**: o campo inline começa em
  1, então não existe instrução para somar zero, e emitir uma seria pedir ao
  encoder algo que ele corretamente recusa.

O acoplamento "+2 só sobre load no offset 0" também caiu: o campo de constante
inline não depende do offset do acesso, e `+2` com load no offset 4 passou.

Arquivo: [aco-constant-sweep.log](aco-constant-sweep.log).

### Controle de fluxo achatado

| Caso | XIR | VGPRs | Resultado |
| --- | --- | ---: | --- |
| `if/else → bcsel` | 11 instr, 9 valores | 5 | idêntico ao ACO |
| `if` aninhado → dois `bcsel` | 15 instr, 13 valores | 6 | idêntico ao ACO |
| `for` de 4 iterações, desenrolado | 10 instr, 8 valores | 3 | idêntico ao ACO |

### O bug que o `if` aninhado revelou

O caso aninhado **falhou** na primeira tentativa, com `-ENOTSUP` — falhou
fechado, não com resultado errado. A causa é real e vale registrar:

`v_cmp_lt_u32` escreve **VCC**, que é um único registrador de wave. O NIR é
livre para agendar os dois compares de um select aninhado antes de qualquer um
dos usos:

```
%14 = ult %8, %13     <- primeiro compare
%16 = ult %8, 0x8000  <- segundo compare, sobrescreve VCC
%20 = bcsel %16, ...  <- ok
%23 = bcsel %14, ...  <- VCC de %14 já foi perdido
```

Dois predicados não podem estar vivos ao mesmo tempo. A correção foi tornar o
compare **preguiçoso**: `nir_op_ult` não emite nada, só registra os operandos,
e o compare é emitido no ponto do consumidor. Assim cada live range de VCC tem
uma instrução de comprimento e o aninhamento funciona sem precisar salvar VCC
em par de SGPRs. Um predicado usado duas vezes emite o compare duas vezes, o
que é correto e mais barato que o spill.

Isso segue o mesmo padrão que o backend já usa para `pending_neg` e
`pending_shl3`: adiar a emissão até o consumidor, em vez de gerar uma
instrução que depois precisa ser desfeita.

---

## Dois testes de host mudaram de negativo para positivo

Ambos codificavam o domínio antigo de constantes, que era **fronteira de
evidência**, não limite de hardware:

- `add` de 3 no caminho SSBO;
- `+2` fora do load no offset 0.

Um terceiro **permaneceu negativo de propósito**: `add` de 63 no caminho
**PUSH**. Esse caminho soma com `s_add_u32` (SOP2, unidade escalar), não com
`v_add_nc_u32` (VOP2, vetorial). A varredura mediu a forma vetorial; estender o
resultado de um encoding para o outro seria exatamente o erro que este projeto
evita. Fica recusado até a forma escalar ser varrida também.

Um novo negativo foi acrescentado: `add` de **0**, que o encoder não tem como
emitir.

---

## Contagens

```
p6_device_matrix   pass=35 unsupported=2 fail=0
abi_device_matrix  pass=9  unsupported=3 fail=0
host: xir_prog 27/15 · isa 32/13 · xirp_multi 28/54
      config 79/26 · xirp_ra 8/2 · xirp_formats 3/3
```

Arquivos: [p6-matrix.log](p6-matrix.log) ·
[p5-regression.log](p5-regression.log).

---

## Ainda UNSUPPORTED — e agora com o motivo exato

Duas formas, não "controle de fluxo" em geral:

1. **Store condicional** (`if (c) A[i]=x; else A[i]=y;`). Precisa de máscara de
   execução: `v_cmp` seguido de `s_and_saveexec_b64`, o corpo, e a restauração
   de `exec`. Nenhum desses encodings escalares foi dumpado deste aparelho
   ainda.
2. **Laço de contagem variável.** Precisa de branch para trás com label, e o
   allocator precisa calcular live range sobre um grafo em vez de um índice
   linear de instrução — dentro de um laço, um valor definido depois de um uso
   ainda está vivo na iteração seguinte, o que um índice linear não expressa.

O item 1 é o mais barato dos dois: é encoding a medir, e o allocator não muda,
porque a execução continua linear. O item 2 é o que realmente exige reescrever
a análise de tempo de vida.
