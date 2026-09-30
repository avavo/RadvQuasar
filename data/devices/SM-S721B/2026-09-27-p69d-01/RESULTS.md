# P6.9d — CVC ligado por padrão, sonda de sombreamento e regressão compute (SM-S721B, 2026-09-27)

Mesmo aparelho, identidade e método de `../2026-09-27-p69c-01/RESULTS.md`.
ICD novo: `icd_p69d.so` SHA-256 `b46742009ee1768b018f02d4b6482f0da6d7e169e951af997aa0001e8564f014`
= série 0001..0009 + header 0008 + **0010** (`RADV_XCLIPSE_CVCINIT` passa a ligado por
padrão; `=0` desliga). Build incremental a partir de `build-p69c-windows.ps1`, 0 warnings.

## 1. CVC por padrão — PROVEN no S721B

Pares `stock → X`, sem nenhuma variável de ambiente em `off`:

| | Pequeno | Grande |
| --- | --- | --- |
| stock | 40/40 | 30/30 |
| **`off` (padrão de fábrica, `cvc_init=1 (default)`)** | **30/30** | **20/20** |
| `nocvc` (`RADV_XCLIPSE_CVCINIT=0`) | 8/10 (1 zero, 1 travamento) | 6/10 (3× parcial `fs=704`, 1 zero) |

O contraste `nocvc` reproduz as falhas de P6.7–P6.9 no mesmo binário: o que as elimina é
o ctx init do bloco CVC. Brutos: `raw/p69c-seq-20260927-140701` (pequeno),
`raw/p69c-seq-20260927-140827` (grande).

## 2. Sonda de sombreamento — FAIL real, anterior a P6.9c

Triângulo que cobre a tela, readback RGBA bruto (`QUASAR_CAPTURE_DIR`), stock antes de
cada execução Quasar, 3 repetições:

| Shader | Stock | Quasar (`icd_p69d` e `icd_ref`) |
| --- | --- | --- |
| `gradient.frag` (cor de `gl_FragCoord`) | gradiente correto, 0/1024 quads 2×2 uniformes | **4096/4096 pixels `00ff00ff`** |
| `varying.vert/.frag` (varying interpolado) | gradiente correto, azul `0xbf` | **3840 `000000ff`, 240 `00ff00ff`, 16 `00ef00ff`** |

`fs_invocations=4096` nos dois drivers: com saída dependente do pixel o Quasar sombreia
por pixel. A razão ~1/4 (`312`/`1024`) só aparece com cor constante, portanto
**não há bug de sombreamento 2×2**.

O bug real: **fora da cor constante, a saída de cor do Quasar está errada.** R e B saem
sempre 0; só G e A carregam valor (G muitas vezes saturado). Até a constante azul
(0,25 / 0,75) desaparece, então não é só entrada (`gl_FragCoord`/varyings): o export de
cor em si está errado. O vermelho constante de P6.5–P6.9 passava porque os bits 20+21
do EXP (P6.5) foram calibrados para aquele único caso. O `icd_ref.so` (sem nada de P6.9c)
dá o mesmo padrão no varying: é anterior a esta sessão. Brutos: `raw/p69d-shade-*`.

## 3. Regressão compute P5/P6 — sem regressão; dois crashes de CPU pré-existentes

Harnesses e SPIR-V recompilados aqui (`build-compute-set.ps1`: `vkl`, `vkm`, 45 SPIR-V;
`spv/add1_N` e `konst/kK` gerados a partir das fontes do repo). Scripts executados **no
aparelho** via `adbshim.sh` (repassa `adb -s X shell "<cmd>"` para `sh -c`).

Scripts originais: P6 `pass=16 unsupported=1 fail=20`, ABI `pass=8 unsupported=3 fail=1`
(`p6-matrix-p69d.log`, `abi-matrix-p69d.log`). Investigado antes de interpretar:

- **Abort no teardown.** `vkl` termina o cálculo (`readback ... wrong=0`) e morre depois
  em `vkDestroyInstance` → `radv_physical_device_destroy` → `ac_destroy_perfcounters`
  (`ac_perfcounter.c:873`): `free(0x2a9)`, detectado pela verificação de ponteiros
  marcados do Android 16 (`SIGABRT`, `rc=134`). `and.spv` 20×: Quasar 20/20, ACO 17/20;
  **`icd_ref.so` (P6.9, sem nada desta sessão): 18/20, mesmo abort.** Pré-existente.
- **SIGSEGV em `spirv_to_nir`.** `vtn_create_builder` rejeita `words[0]` (o número
  mágico do SPIR-V chega sobrescrito) e cai em `vtn_log` (`rc=139`). ~1 em 5 nos casos
  de recusa. Um arquivo SPIR-V fixo que chega corrompido de vez em quando indica
  **corrupção de heap no processo**, provavelmente a mesma origem do `free(0x2a9)`.
  Suspeitos: instrumentação que roda em thread própria (`vk_xclipse_perf.c`,
  `xperf_threads[]`). NÃO INVESTIGADO a fundo.

Com cópias dos scripts que aceitam um readback correto seguido de abort no teardown
(`test-{p6,abi}-device-teardown.sh`, marcados `[teardown abort]`):

| Matriz | Resultado | Referência S926B (P5.2) |
| --- | --- | --- |
| ABI | **`pass=9 unsupported=3 fail=0`** | `pass=9 unsupported=3 fail=0` |
| P6 | `pass=34 unsupported=1 fail=2` | `pass=35 unsupported=2 fail=0` |

As duas falhas de P6 foram repetidas 5× cada: `if/else` 5/5 PASS; `ifstore` e `loopvar`
recusados corretamente (`program_installed=0 fail_closed=1`) em 4/5, e no quinto o
processo morreu com SIGSEGV antes de imprimir, que o script lê como "got an install".
Conclusão: **nenhuma regressão compute atribuível a P6.9c/d**; a instabilidade é CPU
(corrupção de heap) e já existia. Os resultados P5.2 do S926B não mostram esses crashes;
por que só aparecem no S721B não foi investigado.

## Próximos passos, por prioridade

1. **Corrupção de heap** (torna todo teste instável): rodar com
   `LIBC_DEBUG_MALLOC_OPTIONS=guard` (malloc debug do bionic funciona para executáveis de
   shell) para achar quem escreve fora do bloco; começar por `vk_xclipse_perf.c`.
2. **Export de cor não constante**: capturar o PS stock do `gradient.frag` com o
   interposer (`tools/android-amdgpu-ib-capture.c`) e comparar EXP/`SPI_SHADER_COL_FORMAT`/
   `CB_SHADER_MASK` com o ACO. Bloqueia qualquer shader real (P7/P8).
3. Confirmar CVC no SM-S926B.
