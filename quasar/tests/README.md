# Testes ativos e auditorias

| Local/nome | Escopo |
| --- | --- |
| test_*.c | Unidades C do encoder/allocator/backend/logger |
| test_*_evidence.py | Auditorias de evidência histórica, hashes e caminhos |
| test_*verifier.py / test_*summary.py | Parsers/verificadores de matrizes |
| test_repository_audit.py | Links/inventário |
| test_geom3_package.py | Metadados/ativação e recusa de sobrescrita, ELF inválido e ICD não revisado; sem teste GPU |
| graphics/ | Shaders das cenas/probes Vulkan |
| graphics/geom/ | Shaders próprios dos dez casos 0025; geom2 10/10, não teste de jogos |
| nir/, fixtures/, freestanding/ | Inputs/gabaritos e ambiente host |

Execução focada da pasta `quasar/tests`:

```powershell
python -m unittest test_repository_audit test_gpu_report_controls test_diag_logger_verifier test_gta_diag_summary test_vertex_prolog_verifier test_vopd_fix_verifier test_image_layout_verifier test_diag_progress
```

Não equivale a toda descoberta Python nem a teste GPU. Testes legados
dependem de builds rastreados; há falhas históricas CRLF/layout. Não mudar
gabaritos para escondê-las. Fixtures/hashes preservados na reorganização.
[Política](../../docs/validation-and-evidence.md), [scripts](../scripts/README.md).

Matriz de geometria e comparação visual5/0025/stock:
[Fechamento geom2](../../data/devices/SM-S926B/2026-10-04-geometry-0025-closure-16/RESULTS.md).
O runner agora para após timeout/mudança dos contadores completos: não repetir
os casos de hang do visual5 como regressão rotineira.
