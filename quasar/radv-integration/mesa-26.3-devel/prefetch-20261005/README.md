# 0029 — sem CP DMA shader prefetch no 940

Aplicar sobre 0001–0028; entra no geom7. Desativa o prefetch de shader via
CP DMA para o modelo 940; `RADV_XCLIPSE_PREFETCH=1` religa como controle.
Não desativa cópias CP DMA normais, não remove o workaround de dreno e
não converte todo o hardware para GFX11.
[Captura e validação](../../../../data/devices/SM-S926B/2026-10-05-rdr2-dispatch-26/RESULTS.md):
diagnóstico lt2 passou 17,9 min no RDR2 sem novo erro GPU; controles de
geometria/scratch/streaming/P7.2/regressão preservados. Workload nativo de
dispatch não reproduziu o hang, portanto a causalidade não vem só da sonda.

`diag-rdr2-lt2.patch` é addon completo sobre produção 0001–0029. Além do
recorder, tem guard WAIT_AVAILABLE e marcadores GPU. **Não é equivalente
ao geom7 em timing/performance.** O usuário relatou lt2 mais rápido:
[comparação e próximo isolamento](../../../../docs/investigations/rdr2-vulkan/geom7-vs-lt2.md).
Não incorporar o addon inteiro como otimização de produção.
