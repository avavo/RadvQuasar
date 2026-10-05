# rdr2-lt2 — diagnóstico sobre 0001–0029

`AMD_RADV_Quasar_v0.2.5_rdr2_lt2.zip`; histórico da captura RDR2 de 17,9 min,
sem novo erro GPU. Tem recorder e marcadores após dispatch/prefetch/drain,
mais guard winsys WAIT_AVAILABLE, herdado dos diagnósticos anteriores.
[Composição](../../../quasar/radv-integration/mesa-26.3-devel/prefetch-20261005/README.md) ·
[evidência](../../../data/devices/SM-S926B/2026-10-05-rdr2-dispatch-26/RESULTS.md).

O usuário relatou **mais FPS que geom7**. Não supor que diagnóstico implica
menos FPS: o comportamento de espera não é igual. [Revisão](../../../docs/investigations/rdr2-vulkan/geom7-vs-lt2.md).
Não é benchmark pareado nem prova de estabilidade ilimitada; não promover
o recorder inteiro como fix. Os pacotes atuais do A/B são geom8/perf1.
