# P6.4 — investigação da escrita de cor (2026-09-23)

Nenhuma mudança de código sobreviveu desta sessão — todas as hipóteses
testadas (RB+, formato GFX11 do `CB_COLOR_INFO`, bypass do cache
`tracked_regs`, emissão incondicional via `SET_CONTEXT_REG_PAIRS_PACKED`)
foram revertidas depois de resultado negativo ou risco (uma delas travou o
processo de teste, recuperável, documentado). O código do RADV em
`%TEMP%/mesa263-patch-verify-01` está de volta ao estado exato do P6.3
(fix de clear-state intacto, `fs_invocations=206` determinístico), mais um
único `RADV_LOGI` de diagnóstico (inofensivo, só leitura) em
`radv_emit_fragment_output_state()`.

Narrativa completa, tabela byte a byte, decodificação do PS color export e
os cinco testes A/B com resultado estão em
[`quasar/docs/graphics-evidence.md`](../../../docs/graphics-evidence.md),
seção "P6.4 — a escrita de cor isolada a um registro específico, causa não
fechada".

## Evidência bruta preservada

- `data/devices/SM-S926B/2026-09-22-p62-graphics-capture-01/raw/p64/` —
  BO do shader Quasar (`quasar-shader-bo.bin`), IBs capturadas
  (`p64-0000.txt`/`p64-0001.txt` e a variante `p64b-*` pós-tentativa de
  fix), decodificação verbosa completa (`p64-verbose-full.txt`) e o estado
  final acumulado por endereço.

## Resumo de uma linha

O fragment shader está matematicamente correto (par FP16 empacotado R,G em
v0 e B,A em v1 — convenção AMD padrão). `SPI_SHADER_COL_FORMAT` é computado
corretamente como `FP16_ABGR` mas nunca aparece na IB real capturada,
mesmo com o cache de registrador (`tracked_regs`) confirmado vazio (deveria
forçar emissão). Causa exata não identificada — ponto de retomada
documentado no graphics-evidence.md.
