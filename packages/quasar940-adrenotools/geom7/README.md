# v0.2.5-geom7 — RDR2 sem travar (0029)

`AMD_RADV_Quasar_v0.2.5_geom7.zip` contém só `meta.json` e `vulkan.quasar.so`
(ICD **geom6 + 0029**), o formato que o launcher instala.

## O que muda

O RADV pré-carrega o código de cada shader de compute para a cache L2 com uma cópia do CP DMA, logo
depois do dispatch. O driver da Samsung nunca faz isso. No RDR2, ao entrar no gameplay, o
processador de comandos travava justamente depois de um desses dispatches. O geom7 não faz mais esse
pré-carregamento no 940. Com o diagnóstico equivalente (`rdr2-lt2`), o jogo rodou 18 min sem nenhum
erro de GPU. Depois da entrega, o usuário testou este pacote e relatou
**menos FPS que lt2**. "Equivalente" refere-se à base funcional, não ao timing:
lt2 também altera o guard de materialização. [Comparação e limites](../../../docs/investigations/rdr2-vulkan/geom7-vs-lt2.md).

[Patch](../../../quasar/radv-integration/mesa-26.3-devel/prefetch-20261005/0029-xclipse940-no-cp-dma-prefetch.patch) ·
[evidência](../../../data/devices/SM-S926B/2026-10-05-rdr2-dispatch-26/RESULTS.md).

## Validação (S926B)

| Teste | geom7 |
| --- | --- |
| geometria (10 casos) | PASS |
| scratch (fragment e 65.536 threads) | PASS, igual ao stock |
| cópia + barreira + draw, 30 s | PASS |
| 128 dispatches por submit, 60 s | PASS |
| memória escrita pela CPU a cada quadro | PASS |
| P7.2 | 9/9 |
| Nível 1 | 220/220 |

ICD `vulkan.quasar.so`: sha256 `c7aedf1fc410983e…`. Sem recorder de diagnóstico.
ZIP: sha256 `ae5df42a818e3c6711676787c9754515f7add281ebb6c99f66e1b170eaed8cc6`.
`RADV_XCLIPSE_PREFETCH=1` religa o pré-carregamento (só para comparação).

## Limites

Vegetação com triângulos errados no RDR2 continua aberta; FPS e áudio ainda não otimizados.

## Para voltar

Selecionar o geom6.
