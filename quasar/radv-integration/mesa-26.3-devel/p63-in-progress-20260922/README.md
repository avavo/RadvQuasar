# P6.3 — trabalho não commitado encontrado em `%TEMP%`, recuperado

Esta pasta preserva um patch encontrado **sem commit** em
`%TEMP%/quasar-external-refs/mesa263-patch-verify-01` no início da sessão
P6.3 (2026-09-22, à noite). É o mesmo padrão já documentado em
`recovered-20260922/`: trabalho real, testado no aparelho, que nunca chegou
a `git add`.

## O que é

`0001-p63-experiments-as-found.patch` é o diff exato de
`src/amd/vulkan/radv_cmd_buffer.c` e `src/amd/compiler/aco_assembler.cpp`
contra o índice git da árvore (que já continha o baseline de
`recovered-20260922` mais commits desta sessão). Contém:

- Duas mudanças **minhas**, desta sessão P6.3, com resultado negativo limpo
  e reproduzível (ver `quasar/docs/graphics-evidence.md`, P6.3):
  - `aco_assembler.cpp`: bit 19 opcional em EXPs de classe POS
    (`RADV_XCLIPSE_POSEXP_BIT19`).
  - `radv_cmd_buffer.c`: `VGT_GS_MAX_VERT_OUT` para o caminho VS-as-NGG
    (gated a `AC_XCLIPSE_940`).
- **~15 mudanças de uma sessão anterior não identificada**, todas
  já presentes e sem documentação prévia: bypass do primitive-rate combiner,
  `PA_SC_BINNER_CNTL_0` hardcoded aos três valores capturados do stock,
  `PA_SC_NGG_MODE_CNTL=0x100`, `GS_W32_EN` forçado, ajustes de
  `SPI_PS_INPUT_ADDR`, VRS combiner, `PA_SU_HARDWARE_SCREEN_OFFSET=0`,
  `WINDOW_OFFSET_DISABLE`, `ALPHA_TO_MASK_DISABLE`, `MULTI_PRIM_IB_ENA`,
  bits de `PA_SC_AA_CONFIG`, `ALTERNATE_RBS_PER_TILE` desligado para o 940
  (três branches gfx12/gfx11/legado), e um flush de CB metadata/pixel após
  o draw.

## Por que não foi promovido a `0001-xclipse940-quasar.patch`

Essa sessão anterior também deixou **~30 binários `icd-*.so`** em
`/data/local/tmp/quasar-p6-triangle-20260920-01/` no aparelho — um por
mudança testada, nome descritivo (`icd-aa.so`, `icd-baryc.so`,
`icd-breakbatch.so`, `icd-bypass.so`, `icd-wave32.so`, `icd-wgp.so`, etc.),
claramente construídos incrementalmente. **Nenhum resultado, tabela ou
conclusão foi commitado.**

Testados todos nesta sessão (dois lotes completos, mesma sequência,
`QUASAR_QUERY_PROBE=1`):

- Todos terminam em `first_triangle=FAIL`. Nenhum promove a PASS.
- `fs_invocations` varia entre `0` e `312` **sem correlação estável com o
  binário testado**: no primeiro lote, ~24 de 30 binários deram `312`; no
  segundo lote, rodando exatamente a mesma sequência, apenas 2 de 28 deram
  `312` — e não os mesmos dois. `icd-stock-binner.so` sozinho, repetido 4
  vezes isoladas, deu `0` nas quatro. Não é propriedade do binário: é uma
  race condition real, medida, reproduzida em muito mais volume do que a
  observação isolada original do P6.2 (§0k), mas **continua NOT PROVEN** —
  não se filtra por nenhuma das ~30 variações testadas aqui.
- O binário chamado `icd-pass.so` **não passa**; o nome era uma meta, não um
  resultado confirmado no momento em que foi salvo.
- A árvore de trabalho terminou no estado de `icd-wgp.so` (o último build),
  que dá `fs_invocations=0` de forma estável — ou seja, a sessão anterior
  encerrou num estado que **não é** o melhor já alcançado, sem reverter.

## Lição, outra vez

Um binário nomeado com uma hipótese otimista (`icd-pass.so`) não é evidência
de que a hipótese se confirmou — rodar é a única forma de saber. E
instrumentação/experimentos precisam do resultado registrado junto, não só
do binário: sem isso, o trabalho unicamente existe até o próximo
`%TEMP%` ser limpo.
