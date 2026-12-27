# Quasar test records

The dated notes below are historical. Current CI runs XPC host analyzers, shader-cache failure-path tests and [Xclipse policy tests](xclipse-render-policy.c). See the [build record](../radv-integration/vendored-mesa-v050/build-validation.json) for the current results and limitations.

## Quasar 0.5.3 host checks

Run `python quasar/scripts/test-xclipse-policy-host.py` and
`python quasar/scripts/test-command-state-host.py` with a host C compiler.
These exercise policy decisions, extracted RADV setters and task/mesh packets.
The Android and glibc workflows also compile the driver and run their
existing checks. Hardware and CTS remain pending.

## Historical test notes

# Testes ativos e auditorias

Sétima rodada de 19/10: `port-schema-host.c.in`, via `test-port-schema.py`,
compara bytes de chaves/metadados, regras de estágio e emissões de registradores.
O mesmo harness roda no Android. `raster-nir.c` usa `gs_copy_input` e mantém
4.242 casos com o validador real. A evidência inclui dois shaders reais
SPIR-V válidos e três rejeições esperadas por estágio/decoração.
[Resultados e limites](../../docs/investigations/port-policy-schema-r7-20261019.md).

Sexta rodada de 19/10: `test-port-runtime.py` extrai os corpos reais e os
tipos de compilação para comparar 665.600 pares e reinicialização, sem submeter
trabalho GPU. Verificações estruturais Android ficam separadas da sonda real
`vk-android-release-probe.c`, executada em 16 frames por biblioteca.
[Resultados e limites](../../docs/investigations/port-policy-runtime-r6-20261019.md).
A [r5](../../docs/investigations/port-policy-identity-r5-20261019.md) cobre modelo,
IP, módulos e layout do compilador.

Quarta rodada de 19/10: `port-platform-host.c.in`, via `test-port-platform.py`,
compara adaptadores reais de propriedades, cache, orçamento e residência, e
exercita os wrappers de exportação/espera, frames e ordem NIR. O teste
`raster-nir.c` usa a preparação agrupada com o módulo NIR real e validador de debug.
[Escopo e evidência](../../docs/investigations/port-policy-platform-r4-20261019.md).

Terceira rodada de 19/10: `port-routing-host.c.in`, via `test-port-routing.py`,
compara os corpos/call blocks reais de seleção de formato, planos, decode,
descritores e registradores GS. O runner verifica o header sync em C/C++ pelo
NDK nas duas ordens de include.

Segunda rodada de 19/10: `port-integration-host.c.in` compara corpos reais de
DRM/cache/BO e expressões de capacidades contra snapshot anterior, em oito
configurações Android/build/virtio. `test-port-integration.py` extrai as funções
e aplica os mocks de dependências.

Fonte candidato de 19/10: [políticas residuais do port](../../docs/investigations/port-policy-reimplementation-20261019.md).
Os templates `port-linear-clear-harness.c.in` e `port-register-harness.c.in`
recebem os corpos reais anterior/candidato via `test-port-policy.py`. São
comparações no host com dependências simuladas, separadas de execução GPU.

Atual: [revisão de MM Memory r2](../../docs/investigations/mm-memory-r2-review-20261019.md),
com 96 logs existentes reexaminados e limites de alias/avaliador ainda abertos.
Os 50 retornos 0 e 46 retornos 1 incluem caminhos com perdas; o total de PASS
do avaliador não representa 96 comparações exatas nem teste no jogo.
Anterior: [0.4.5 R4 RE4 Auto e fechamento BCN](../../docs/investigations/quasar-045-re4-checkpoint-20261018.md).
Os 118 processos R4 e os 12 controles da atualização automática pertencem
a bibliotecas distintas. [Resultados públicos](../../docs/reports/validation-20261018/README.md).
As entradas abaixo preservam testes e contratos históricos.

Entrega atual: [Paridade](../radv-integration/magellan-quasar4-parity/README.md), com [resultados por hash](../../data/devices/SM-S926B/2026-10-14-parity-final/README.md). A bateria nativa anterior de 232 pares e os oito pares finais têm hashes distintos. Dois controles de min/max são SKIP, não PASS.

Perfil histórico: [perf-restored](../../packages/quasar940-adrenotools/perf-restored/README.md).
0033–0039 recolocados; contratos 0030–0032/addons abaixo continuam históricos.
`test_rollback_profile.py` verifica a série ativa não contígua, defaults,
retirada de BCn/ASTC e preservação dos resultados históricos do rollback.
Testes host não provam correção visual no Cuphead.

| Local/nome | Escopo |
| --- | --- |
| test_*.c | Unidades C do encoder/allocator/backend/logger |
| test_*_evidence.py | Auditorias de evidência histórica, hashes e caminhos |
| test_*verifier.py / test_*summary.py | Parsers/verificadores de matrizes |
| test_repository_audit.py | Links/inventário |
| test_extensions250.py | 13 contratos: 226 + 24 = 250 e lista medida no aparelho igual à esperada, gating 940, raw access chains fora, partitioned waterfall, OOO rast desligado, knob, perfil 0044, guardas da sonda/runner; não é CTS |
| test_extension_audit.py | 29 contratos: delta de extensões, fields/limites preservados, registry/Android privado, perf-restored intacto, API gating e runners bounded; host não é CTS nem prova GPU |
| test_adpf_0038.py / adpf_lifecycle_device.c | Contratos do patch, concorrência/teardown do C real no Android com mock ADPF; sem hints reais ou submit/GPU |
| test_wrapper_name_0039.py / test_cuphead_upload.py | Escopo da identificação 940 e addon limitado/private de upload BC3; host não prova o jogo |
| test_geom3_package.py | Metadados/ativação e recusa de sobrescrita, ELF inválido e ICD não revisado; sem teste GPU |
| test_rdr2_diag_package.py | Metadados/pinning da base 0025 e escopo do A/B de materialização; não teste de estabilidade do jogo |
| test_bcn_0030.py / test_bcn_0031.py | Roteamento/extent/planos, default 940, chave de especialização, estatísticas e LUT opcional; checks host, não prova GPU |
| test_bcn_0032.py / astc_pack_host.cpp / astc_policy_host.c | Opt-in/carriers, funções reais de rota/swizzle e packer compartilhado com oráculo Arm independente; qualidade reportada separadamente, não teste GPU |
| test_bcn_capability_regression.py | Recusa de diferenças em células antigas, CAP inesperada ou readback truncado; não flexibiliza o oracle dos formatos novos |
| test_bc123_review.py | Rejeita driver/referência incorretos, guards, readbacks incompletos e alpha inválido; permite alpha interpolado ou swizzle somente nas operações que o alteram |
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
