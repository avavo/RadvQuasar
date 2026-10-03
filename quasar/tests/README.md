# Testes ativos e auditorias

| Local/nome | Escopo |
| --- | --- |
| test_*.c | Unidades C do encoder/allocator/backend/logger |
| test_*_evidence.py | Auditorias de evidência histórica, hashes e caminhos |
| test_*verifier.py / test_*summary.py | Parsers/verificadores de matrizes |
| test_repository_audit.py | Links/inventário |
| graphics/ | Shaders das cenas/probes Vulkan |
| nir/, fixtures/, freestanding/ | Inputs/gabaritos e ambiente host |

Execução focada da pasta `quasar/tests`:

```powershell
python -m unittest test_repository_audit test_gpu_report_controls test_diag_logger_verifier test_gta_diag_summary test_vertex_prolog_verifier test_vopd_fix_verifier test_image_layout_verifier test_diag_progress
```

Não equivale a toda descoberta Python nem a teste GPU. Testes legados
dependem de builds rastreados; há falhas históricas CRLF/layout. Não mudar
gabaritos para escondê-las. Fixtures/hashes preservados na reorganização.
[Política](../../docs/validation-and-evidence.md), [scripts](../scripts/README.md).
