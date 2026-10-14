# P0/P1 — SM-S926B / Xclipse 940

SO final `3e8fa2dc6754dfdc501b9357e20265236884df63d083ff13d4c31e24eb5dd276`. [Implementação, fontes e limites](../../../../docs/investigations/format-p01-20261012.md). [Manifest](public/validation.json).

| Grupo | ICD direto | Wrapper |
| --- | --- | --- |
| RGB8 | 46 PASS | 46 PASS |
| Operações P0 (FP16, RGB10, RGBA8, depth/stencil, host) | 37 PASS | 37 PASS |
| Auditoria de 18 formatos | 252 consultas / 117 criações PASS | 252 / 117 PASS |
| RGBA8 transfer/requisitos | 12 PASS | incluído no grupo P0 |

Controle Samsung: 25 PASS pelo loader do sistema, sem host extension. RGB8 desligado: 252 consultas / 113 criações PASS. Counters zero/estáveis em cada rodada registrada. Testes não são contagens de casos CTS e incluem consultas, requisitos e operações sobrepostas.

`raw/baseline-report.json` e `raw/release-report.json` foram obtidos com o coletor corrigido, 298 entradas cada. `format-delta.json` mostra mudanças em 64 entradas, sobretudo retirada de COPY_IMAGE_INDIRECT_DST quando não havia TRANSFER_DST. Apenas RGB8 UNORM recebeu o fallback P1. Nenhuma flag storage de depth/stencil foi habilitada.

`raw/baseline-host-rgba-diagnostic.log` preserva a falha anterior: CPU PASS, GPU com 244/24 bytes incorretos; não é resultado do SO final. A baseline usa a build inicial da revisão r9 (`70aaeaab…`), conforme hash no manifest. Os snapshots `.before/.after` são os seis contadores do kernel; logs não contêm serial ADB, assets de jogos ou dumps de memória.

Sem CTS/validation layers, partidas, benchmark, importação AHB ou validação de YCbCr/PVRTC. O perfil público 52457 permanece anterior a esta rodada.
