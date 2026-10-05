# v0.2.5-geom4 — base de scratch do 940 (0026)

`AMD_RADV_Quasar_v0.2.5_geom4.zip` contém só `meta.json` e `vulkan.quasar.so`
(ICD **geom2 + 0026**), o formato que o launcher instala. Sem o companion BCn do
[geom3](../geom3/README.md).

## O que muda

No geom2, **todo shader que usa scratch** (spill de registradores, arrays com índice
dinâmico) acessava a memória errada: page fault, hang e resultado zero. O 940 executa
ISA GFX11, em que o scratch usa a base programada no hardware
(`COMPUTE_DISPATCH_SCRATCH_BASE`, `SPI_GFX_SCRATCH_BASE`); o caminho GFX10_3 do RADV
não programava essa base. O driver da Samsung programa. **No jogo:** o RDR2 ainda
trava ao entrar no gameplay; ver o [geom5](../geom5/README.md).

[Patch e evidência](../../../quasar/radv-integration/mesa-26.3-devel/scratch-base-20261005/README.md).

## Validação (S926B)

| Teste | geom2 | geom4 |
| --- | --- | --- |
| scratch compute, 1 workgroup | 64/64 errado, page fault + hang | PASS, igual ao stock |
| scratch fragment | nada desenhado, page fault + hang | PASS, `30ec87ce` = stock |
| scratch com 8.192 workgroups simultâneos | 4096/4096 errado (64 WG), page fault | PASS, 524.288 threads |
| geometria (10 casos) | PASS | PASS |
| P7.2 | 9/9 | 9/9 |
| Nível 1 | 220/220 | 220/220 |

ICD `vulkan.quasar.so`: sha256 `584498364e9bd491…`. Sem recorder de diagnóstico.

## Para voltar

Selecionar o geom2 ou o geom3.
