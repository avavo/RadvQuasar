# v0.2.5-geom6 — preâmbulos liberados só depois da GPU (0028)

`AMD_RADV_Quasar_v0.2.5_geom6.zip` contém só `meta.json` e `vulkan.quasar.so`
(ICD **geom5 + 0028**), o formato que o launcher instala.

## O que muda

Ao entrar no gameplay, o RDR2 passa a usar tessellation pela primeira vez. O
driver então recria os preâmbulos da fila e liberava os antigos na hora, enquanto a GPU ainda ia
usá-los. O kernel da Samsung não segura essa memória até a GPU terminar, como o kernel da AMD faz.
O resultado era page fault e travamento. O geom6 espera a fila esvaziar antes de liberar. É
candidato à correção do `ERR_GFX_STATE`. **No jogo:** sem o page fault, mas ainda trava no mesmo ponto.

[Patch e evidência](../../../quasar/radv-integration/mesa-26.3-devel/preamble-lifetime-20261005/README.md).

## Validação (S926B)

| Teste | geom6 |
| --- | --- |
| geometria (10 casos) | PASS |
| scratch (fragment e 65.536 threads) | PASS, igual ao stock |
| cópia + barreira + draw, 30 s | PASS |
| P7.2 | 9/9 |
| Nível 1 | 220/220 |

ICD `vulkan.quasar.so`: sha256 `71a9dc787d8db940…`. Sem recorder de diagnóstico.
ZIP: sha256 `390f95285f253a8f007ded2bd609faf007601dc37deb5b7c1ff15442add6a988`.

## Para voltar

Selecionar o geom5 ou o geom4.
