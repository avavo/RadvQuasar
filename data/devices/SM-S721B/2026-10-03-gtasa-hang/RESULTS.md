# SM-S721B — hang de GPU em GTA SA: reprodução, isolamento e workaround (2026-10-03)

**Setup:**
- GameNative (`app.gamenative`), contêiner Bionic, `wrapper-gamenative`, Proton 10 ARM64EC.
- GTA San Andreas (`gta-sa.exe`, x86, DX9) com DXVK 2.7.1; Memory Resource Type = auto (o 0017
  recusa o dma-heap e o "auto" cai no opaque).
- ICDs compilados no PC do colaborador a partir de Mesa `e1f3f372` + série do `main`; 0001–0022
  aplicam limpo.

Os logcats completos ficam privados, porque têm atividade de outros apps do usuário. Aqui só
estão as linhas `QUASAR_DIAG` do processo do jogo.

## Linha do tempo

| ICD / variável | Resultado |
| --- | --- |
| Produção 0022 | DEVICE_LOST ~54 s após o início, com GPU a 100 % logo antes. Mesmo hang do SM-S926B |
| diag7-split (single-CS ativo: 21/21 ioctls com 2 IBs) | DEVICE_LOST ~31 s (`sync.materialize` ETIME, age 5139 ms). **Batching descartado** |
| diag7 + `RADV_DEBUG=hang` | PASS: mais de 4 min, 26 fps |
| diag7 + `RADV_DEBUG=syncshaders` | PASS: mais de 4,5 min, 26 fps, 0 STALL |
| diag8 sem variáveis | DEVICE_LOST ~54 s, dump completo ([`diag8-stall-dump.txt`](diag8-stall-dump.txt)) |
| diag8 + `QUASAR_DIAG_WAIT_IDLE=1` | Travamentos repetidos de 5–10 s, cada um liberado por timeout + reset do kernel ([`diag8-testC-dump.txt`](diag8-testC-dump.txt)) |
| **0022 + 0023 proposto (`RADV_XCLIPSE_HANG_WA` padrão = 1)** | **PASS: 9 min (14:15:35 → 14:24:39), 26 fps, sem DEVICE_LOST** |
| 0022 + 0023 com `RADV_XCLIPSE_HANG_WA=0` | DEVICE_LOST aos 34 s (controle: o hang volta) |
| 0022 + 0023 com `RADV_XCLIPSE_HANG_WA=2` | Tela preta e DEVICE_LOST |

## Diagnóstico

Análise completa em [`quasar/docs/gpu-hang-hipotesis-20261003.md`](../../../../quasar/docs/gpu-hang-hipotesis-20261003.md).

- **Onde o ME para:** num `WAIT_REG_MEM` (igualdade, máscara 0xffffffff) sobre o fence do command
  buffer. No teste A esperava ref=0x73/0x74 e havia now=0x72; no teste C, em todos os dumps, now=0
  ou o valor de uma execução anterior.
- **Quem devia escrever:** um `RELEASE_MEM CACHE_FLUSH_AND_INV_TS`, do flush CB/DB de um barrier
  ou do fim do command buffer. Esse fence nunca é escrito.
- **Estado da GPU:** o pipe 3D está ocioso; não há DMA, GCR, page fault nem stall de UTCL2.
- **Por que a espera ociosa não resolve:** no teste C, o que libera é o timeout de 5 s + reset do
  kernel (GTO_S subiu de 4 para 18), não uma escrita atrasada.

## Regressão do ICD com o 0023

- Nível 1:
  - 0022 vs 0022 + 0023: **220/220** ([`report-s0022-vs-fixhang.md`](report-s0022-vs-fixhang.md));
  - stock vs 0022 + 0023: 210/220 ([`report-stock-vs-fixhang.md`](report-stock-vs-fixhang.md)).
- Série do mantenedor no SM-S721B: p71e vs 0022 = 220/220 ([`report-p71e-vs-s0022.md`](report-p71e-vs-s0022.md)).
- Compute: ABI `9/3/0` ([`abi-s0022fh.log`](abi-s0022fh.log)), P6 `35/2/0` ([`p6-s0022fh.log`](p6-s0022fh.log)).
- `vk_ahb_probe` pela HAL: 22/3, o mesmo perfil do stock.

## Pendente

- Cuphead e o SM-S926B com o 0023.
- FPS em jogos limitados por GPU (o custo do modo 1 não foi medido).
- Isolar qual estado anterior perde o `RELEASE_MEM`, para um fix mais barato que o drain
  depois de cada draw.
