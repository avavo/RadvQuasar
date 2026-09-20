# P5.2 — oito valores vivos, 10 VGPRs, e a matriz consolidada

Data: 2026-09-20. SM-S926B, Android 16, `S926BXXSHDZH3`, SoC `s5e9945`,
serial `RQCWC05E23D`, sem root. Base Mesa `26.3.0-devel`
`e1f3f372c4a661cd0e71a0cdafc4d469d56ecf35`.
ICD SHA-256 `626DB90A7626CE5B...` (completo em [manifest.json](manifest.json)).

## Verificação do estado anterior antes de avançar

Antes de acrescentar nada, o estado declarado no fechamento anterior foi
reconferido em vez de assumido:

- o ICD reconstruído do código commitado deu SHA-256 `D70CC3F3F0536A91...`,
  **idêntico** ao registrado em `2026-09-20-p5-final-01/manifest.json` — ou
  seja, o código no repositório reproduz o binário que foi validado;
- a matriz P6 reproduziu `pass=15 unsupported=0 fail=0`;
- a regressão P5 reproduziu `pass=9 unsupported=3 fail=0`;
- as seis suítes host passaram.

Só depois disso o trabalho novo entrou.

## PROVADO NO S926B: oito valores vivos, 10 VGPRs

`vk_live8.comp` calcula oito valores independentes de `x` e `y` e só os reduz
no fim, então nenhum pode ser dobrado em outro e todos precisam sobreviver até
a redução:

```
c[i] = (x^y) + (x&y) + (x|y) + min(x,y) + max(x,y) + (x>>3) + (y<<2) + (x-y)
```

| Métrica | Valor |
| --- | --- |
| Instruções XIR | 22 |
| Valores virtuais | 20 |
| **`num_vgprs` derivado** | **10** |
| `num_sgprs` | 12 |
| `exec_size` | 156 bytes |
| `RSRC1` | `0x002c0002` |
| Resultado | 64/64 corretos, `guard_violations=0` |

O detalhe que importa: **`RSRC1` mudou.** Em todos os kernels anteriores o
campo `VGPRS` era 0; aqui é 2, porque `(10−1)/4 = 2`. Isso fecha o laço da
derivação de `ac_shader_config` de ponta a ponta — o número de registradores
que o allocator escolheu chegou ao registrador de lançamento e o hardware
executou com ele.

O ACO compilou o mesmo SPIR-V no mesmo ICD e produziu saída idêntica:

```
Quasar  out_first=000c4200 out_last=000c5d45
ACO     out_first=000c4200 out_last=000c5d45
```

Arquivos: [live8-quasar.log](live8-quasar.log) ·
[live8-aco.log](live8-aco.log).

Só operações já provadas foram usadas (`xor`, `and`, `or`, `min`, `max`,
`lshr`, `shl`, `sub`), de propósito: assim uma falha aqui seria problema de
allocator ou de budget, não uma pergunta nova sobre encoding.

## Um bug latente encontrado ao levantar o budget

`SGPU_XIRP_MAX_INSTRS` era 12, o que nenhum shader interessante cabia. Subir
para 40 expôs um risco que o budget pequeno escondia: `finish()` escreve o
bloco de metadata em **words fixas** `0x140/4..0x14c/4` (80..83). Um programa
executável que alcançasse a word 80 seria sobrescrito pela metadata —
silenciosamente, produzindo um programa errado em vez de um que falha.

O guard que existia (`n + 70 > 16384`) checava contra o tamanho do BO de
64 KiB e não protegia nada disso. Foi substituído por um guard contra o offset
real da metadata, que recusa com `-ENOTSUP`. `live8` usa 39 words, bem abaixo
do teto, mas o limite agora é explícito em vez de acidental.

Isso é o tipo de coisa que o budget antigo tornava impossível de encontrar:
não era um bug enquanto nenhum programa podia crescer.

## Matriz consolidada

O item que faltava como entregável: uma matriz única em
[`quasar/docs/compute-matrix.md`](../../../../quasar/docs/compute-matrix.md),
com quatro estados que não são intercambiáveis — `PROVEN`,
`IMPLEMENTED / NOT PROVEN`, `NOT TESTED`, `UNSUPPORTED`. `NOT TESTED` nunca é
escrito como `UNSUPPORTED`: a distinção é entre "não medimos" e "há um motivo
técnico registrado".

## Contagens finais

```
p6_device_matrix   pass=16 unsupported=0 fail=0
abi_device_matrix  pass=9  unsupported=3 fail=0
host:  xir_prog 26/16 · isa 32/13 · xirp_multi 25/55
       config 79/26 · xirp_ra 8/2 · xirp_formats 3/3
```

Arquivos: [p6-matrix.log](p6-matrix.log) ·
[p5-regression.log](p5-regression.log) · [host-tests.log](host-tests.log).

## O que continua faltando, e por quê

Sem eufemismo — esta rodada **não** fechou o compute:

- **Controle de fluxo: UNSUPPORTED.** É o maior item isolado e bloqueia mais do
  que a lista sugere. Não é só `if`/`loop`: o allocator calcula live range
  sobre um índice linear de instrução, e passar para um grafo é reescrevê-lo.
  Enquanto isso não existir, qualquer shader com desvio é recusado — o que
  inclui a maior parte de código real.
- **LDS, barriers, atomics: NOT TESTED.** LDS depende de barriers, e barriers
  dependem de medir a semântica de sincronização nesta peça em vez de presumir
  de outra AMD.
- **Images/samplers: NOT TESTED.** Dependem do ABI de descriptor de imagem,
  que é um formato diferente do de buffer e ainda não foi lido.
- **64-bit, vectors, conversions: NOT TESTED.** Independentes dos anteriores, e
  provavelmente o caminho mais curto para ampliar cobertura.
- **UBO, dynamic offsets, descriptor indexing: NOT TESTED.**
- **`mul`: NOT TESTED**, encoding já decodificado (VOP3 `0x32c`).
- **Workgroup Z e TGID.y/z: UNSUPPORTED / NOT TESTED** respectivamente.
- **16/32 VGPRs: NOT TESTED**; o teto do allocator é 16 e o máximo executado é
  10. **Spill continua UNSUPPORTED.**

Avaliação honesta do critério de saída do P5.2 ("compute fechado o suficiente
para não ser mais o bloqueador"): **o compute deixou de ser o bloqueador para
shaders escalares lineares, e continua sendo o bloqueador para qualquer shader
com controle de fluxo.** CFG é o próximo trabalho, e é grande.
