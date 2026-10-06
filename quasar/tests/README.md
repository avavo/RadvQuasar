# Testes ativos e auditorias

| Local/nome | Escopo |
| --- | --- |
| test_*.c | Unidades C do encoder/allocator/backend/logger |
| test_*_evidence.py | Auditorias de evidência histórica, hashes e caminhos |
| test_*verifier.py / test_*summary.py | Parsers/verificadores de matrizes |
| test_repository_audit.py | Links/inventário |
| test_geom3_package.py | Metadados/ativação e recusa de sobrescrita, ELF inválido e ICD não revisado; sem teste GPU |
| test_rdr2_diag_package.py | Metadados/pinning da base 0025 e escopo do A/B de materialização; não teste de estabilidade do jogo |
| test_bcn_0030.py / test_bcn_0031.py | Roteamento/extent/planos, default 940, chave de especialização, estatísticas e LUT opcional; checks host, não prova GPU |
| test_bcn_0032.py / astc_pack_host.cpp / astc_policy_host.c | Opt-in/carriers, funções reais de rota/swizzle e packer compartilhado com oráculo Arm independente; qualidade reportada separadamente, não teste GPU |
| test_bcn_capability_regression.py | Recusa de diferenças em células antigas, CAP inesperada ou readback truncado; não flexibiliza o oracle dos formatos novos |
| test_geom8_perf1_package.py | Metadados/escopo e addon de uma linha; estabilidade de jogo continua não comprovada |
| test_capture_block.c | Três controles do interposer com fd=-1; verifica recusa de CS opt-in e passthrough padrão, sem GPU |
| test_diag_blob.c / test_memsync_capture_paths.py | Gravação binária/checkpoint sem GPU; controle de caminhos/tamanhos privados do coletor, não prova de captura de TDR |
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
