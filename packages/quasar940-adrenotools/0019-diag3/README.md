# Quasar v0.1.9-diag3 — captura de memória/sync nos jogos

ID **Quasar-v0.1.9-diag3**, ARM64/API 34, Avavo/Soula. [Metadados](meta.json).
Mesa `e1f3f372` + 0001–0019 + addon diag3 separado
([fonte](../../../quasar/radv-integration/mesa-26.3-devel/memsync-diag3-20261002/README.md)).
Build de diagnóstico: não muda feature, timeout nem resultado, e não serve para medir FPS.

| Artefato | Bytes | SHA-256 |
| --- | --- | --- |
| ZIP | 4195919 | `8dedb36ffa1d7082cc5f2d5e8d43fed5e09f9a2ffc9686bdc9829a4bebb752da` |
| SO stripped | 18301184 | `5f91bad0d93e939750850dc766d544a135963b4caf8405f8480c12d5f0160eee` |

O ZIP está em `Download/AMD_RADV_Quasar_v0.1.9-diag3.zip` no SM-S926B (hash conferido) e em
`C:/Users/usuario/Downloads/`. Nenhuma importação ou seleção automática.

Uso: importar e selecionar no Ludashi, manter Proton/DXVK, auto/BCn e o contêiner, e jogar até
a falha. Para a série temporal, antes do jogo rodar
`python quasar/scripts/memsync.py start --label <rotulo>` e depois
`python quasar/scripts/memsync.py collect --label <rotulo>`. Fazer o mesmo com o driver Samsung
como controle.

Regressão no aparelho contra 0019: 57 cenas 220/220 idênticas, AHB 14/14, opaque/native-dma/image
PASS. Gameplay com diag3: **NOT TESTED** no fechamento.
[Evidência](../../../data/devices/SM-S926B/2026-10-02-memsync-diag3-07/RESULTS.md).
