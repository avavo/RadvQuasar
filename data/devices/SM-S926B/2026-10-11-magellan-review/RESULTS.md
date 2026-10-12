# MAGELLAN 940 — controles de 2026-10-11

[Relatório técnico](../../../../docs/investigations/magellan-review-20261011.md). Fonte/build/replay PASS; partida/FPS/RAM NOT TESTED. Hardware SM-S926B de 12 GB. Classe de 8 GB simulada apenas no teste concorrente CPU.

[validation.json](validation.json) registra o hash final, 58 controles BCn, requisitos 408, oracle ASTC, masks/arrays e limites. [source-replay.json](source-replay.json) fixa 121 arquivos; [regmap-control.json](regmap-control.json) compara os offsets compartilhados. Assets proprietários e buffers/capturas brutos permanecem locais.

[GPUinfo 52457](https://vulkan.gpuinfo.org/displayreport.php?id=52457) confirmado. Report headless direto, sem WSI/present ou certificação CTS. [Report publicado](gpuinfo-report.json), [normalização](gpuinfo-normalization.json) e [receipt](publication.json). Sem serial ADB.
