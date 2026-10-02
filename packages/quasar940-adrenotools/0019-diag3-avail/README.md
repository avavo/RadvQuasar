# Quasar v0.1.9-diag3-avail — A/B do guard de materialização

ID **Quasar-v0.1.9-diag3-avail**, ARM64/API 34, Avavo/Soula. [Metadados](meta.json).
Igual ao [diag3](../0019-diag3/README.md) mais **uma** mudança: os guards de materialização
esperam o fence existir (`WAIT_AVAILABLE`), não o sinal. Origem: JimVulkan/radv-xclipse `56c6729`
(MIT, atribuição na fonte).
[Delta](../../../quasar/radv-integration/mesa-26.3-devel/memsync-diag3-20261002/avail-ab.patch).

**Experimento, não correção.** Usar só depois da captura do mesmo jogo com o diag3, trocando
apenas o ICD.

| Artefato | Bytes | SHA-256 |
| --- | --- | --- |
| ZIP | 4196154 | `80caba6c3a3915d4d85d42bff67474899f94d735619df69900d7634ba2b86d1f` |
| SO stripped | 18301328 | `84e38629c62329a7aa9fe5b5f156abd0cd2b69378840c8552827026c4c9b76b8` |

No aparelho em `Download/AMD_RADV_Quasar_v0.1.9-diag3-avail.zip` (hash conferido).

Controle medido: um present depois de um dispatch de ~800 ms retorna em 0,09–0,20 ms (diag3:
795–799 ms; Samsung: 0,02–0,05 ms). As 57 cenas saem idênticas ao diag3 (220/220).
**Cuphead TESTED / FAIL:** timeouts/stalls continuam em três sessões, GTO global total 108;
ausência de FAULT do guard não significa ausência de hang. GTA nesta variante NOT TESTED.
[Capturas e próximo A/B](../../../data/devices/SM-S926B/2026-10-02-cuphead-memsync-08/RESULTS.md).
