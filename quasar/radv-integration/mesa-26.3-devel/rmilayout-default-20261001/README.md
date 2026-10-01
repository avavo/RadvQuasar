# 0016 — `CB_RMI_GL2_CACHE_CONTROL` no layout do 940 por padrão (2026-10-01)

`0016-rmilayout-default-on.patch` aplica sobre a série 0001–0015 (ordem em
[`../README.md`](../README.md)). Dois arquivos, `src/amd/common/ac_gpu_info.c` e
`ac_cmdbuf.c`: o knob `RADV_XCLIPSE_RMILAYOUT` do patch 0009 passa a valer
`!= 11` em vez de `== 10`.

| Configuração | Valor de `CB_RMI_GL2_CACHE_CONTROL` |
| --- | --- |
| padrão (layout MGFX2, posições GFX10.3) | `0x00800040` = stock |
| `RADV_XCLIPSE_RMILAYOUT=11` / `debug.radv_xclipse_rmilayout=11` | `0x00880004` (ramo do 0007, só para A/B) |

**Por quê:** o 0007 (P6.9) moveu `COLOR_WR_POLICY`/`DCC_WR_POLICY` para as
posições GFX11, mas o header do kernel do 940 mantém as posições GFX10.3 nesse
registro e o stock escreve `0x00800040`
([auditoria](../../../docs/register-layout-audit-20260927.md), achado 1). A
mudança de valor do 0007 (`CACHE_NOA` = 2 em `COLOR_RD_POLICY`) continua.

**PROVEN no SM-S926B** ([resultados](../../../../data/devices/SM-S926B/2026-10-01-p71b-confirm-01/RESULTS.md)):

- valor capturado no command stream: `0x00800040` com o 0016, `0x00880004` com
  `=11`, `0x00800040` no stock;
- Nível 1: 220/220 contra o ICD sem o 0016, 210/220 contra o stock (inalterado);
- triângulo 10/10 nas duas geometrias; compute ABI `9/3/0`, P6 `35/2/0`.

ICD resultante: `icd_p71b_0016.so`, SHA-256
`aa5c4c96105c228bdab7b4815919211908f57447e154ec05badac36e6abbe16a`.

Numeração: se os patches de memória importada (p71d/p71e, ainda fora do
repositório) entrarem depois, eles passam a 0017+.
