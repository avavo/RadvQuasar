# Scripts ativos

Entrega atual: MM Memory r2, compilado com `build-vendored-mesa.ps1` e o
perfil explícito `vendored-mesa-spiderman-alias-20261018/source.json`.
Os helpers ainda têm R4 RE4 Auto como padrão; siga o [build](../BUILDING.md).
`run-spiderman-alias-controls.sh` executa a matriz focada;
`evaluate-spiderman-alias-controls.py` tem limitações de aprovação descritas na
[revisão de 19/10](../../docs/investigations/mm-memory-r2-review-20261019.md).
`analyze-xclipse-memory-trace.py` analisa capturas existentes;
`configure-spiderman-logs.py` altera o atalho e pode ativar logs/iniciar o jogo.
Use os [seletores BCn](../../docs/bcn-configuration.md) para configuração normal.

`validate-re4-auto-profile.py` e `package-re4-auto-profile.py` pertencem à
entrega anterior R4 RE4 Auto.
[Reprodução e limites desse checkpoint](../../docs/investigations/quasar-045-re4-checkpoint-20261018.md).
`publish-re4-checkpoint.py` publica resumos revisados e logs sintéticos, mantendo
os originais locais. `QUASAR_ADB_SERIAL` seleciona o alvo e
`QUASAR_DEVICE_SERIAL` fornece o serial esperado para a guarda de identidade.
Temperaturas são registradas sem pausa automática. Os helpers de diagnóstico
podem ativar logs/reiniciar o aplicativo; não são presets de uso normal.

Os perfis abaixo preservam os entrypoints históricos.

Entrega de paridade 14/10: `prepare-quasar4-parity.py`, `build-quasar4-parity.ps1`,
`build-parity-probes.py`, `summarize-parity-device.py` e `package-quasar4-parity.py`.
[Perfil, reprodução e limites](../radv-integration/magellan-quasar4-parity/README.md).

Build da entrega: `build-quasar4-parity.ps1`; aplicação: `prepare-quasar4-parity.py`; replay: `verify-mesa-series.py --profile quasar4-parity`. O perfil MAGELLAN isolado continua disponível com seus helpers próprios.


Perfil histórico: [perf-restored](../../packages/quasar940-adrenotools/perf-restored/README.md),
verificar com `verify-mesa-series.py --profile perf-restored`. O empacotador
assume `perf-restored`: desempenho/identidade mantidos, BCn/ASTC e addons fora.
Outras variantes permanecem históricas e explícitas. Não executar sondas GPU
com o jogo aberto.

Prefixos ordenam build, execução, coleta e análise sem mudar entrypoints.
Novos builds usam `quasar/build-*`, ignorados; não sobrescrever sessão antiga.

| Família | Papel |
| --- | --- |
| build-*.ps1 | Compilar probes/backend; [guia](../BUILDING.md) |
| run-*-device.sh / test-*-device.* | Matrizes no aparelho; não executar com jogo aberto |
| collect-* / capture-* / memsync-* | Coleta; outputs integrais podem ser privados |
| memsync.py | Suporta recorder rdr2-diag3 e blobs privados limitados de IB/BPMD; rejeita paths fora do app e arquivos incompletos |
| analyze-* / summarize-* | Interpretação offline; não são testes GPU |
| verify-* / compare-* | Revalidação/comparação de evidência |
| repository-audit.py | Inventário e links, sem aparelho |
| compare-extension-audit.py | Delta exato de anúncios/features, recusa retiradas e alterações de limites/formatos; enumeração não prova execução |
| audit-extension-registry.py | Cruza listas realmente coletadas com registry pinado, dependências/APIs/features e diferença ICD/Wrapper; não habilita extensões |
| run-extension-barycentric-device.sh / run-extension-scenes-device.sh | Sondas/regressão dos candidatos: recusa jogos, waits/timeout limitados, interrompe em erro/mudança dos contadores GPU |
| test-astc-pack.py / test-astc-policy.py | Encoder/packer GLSL compartilhado em C++ + decoder oficial Arm; compila funções reais de rota/swizzle em C. Não prova GPU |
| build-astc-probe.ps1 / run-astc-device.sh | Controle ASTC nativo para o 940; execução futura recusa jogo e para na primeira falha/timeout/mudança SGPU |
| build-astc-package.ps1 | Default perf-restored/replay36: 0001–0029 + 0033–0039, sem BCn/ASTC 0030–0032/addons. Variantes históricas explícitas; sem Wrapper/layer externa |
| build-adpf-lifecycle-test.ps1 | C real ADPF com mock de libandroid; concorrência/teardown sem Vulkan/submit/GPU nem hints reais |
| run-extension-batch250-device.sh / run-extension-wrapper.sh | Sonda do lote 0044 direto, enable-all e pela rota Winlator (loader do imagefs + Wrapper + adrenotools); recusa jogos e para se os contadores mudarem |
| verify-mesa-series.py | Default22; `--through 39` verifica perf6-r2 histórico; `--profile extensions1/2/3/4/250` preserva exclusão0030–0032 e verifica os novos candidatos sem compilar/executar GPU |
| run-cuphead-name-ab.sh | A/B de seleção BC1–BC3 por nome com a camada instalada; r1/r2/stock, legacy/core, recusa jogo aberto/alias KHR e para se os contadores GPU mudarem |
| build-cuphead-a8-probe.ps1 / run-cuphead-a8-ab.sh | A8/R8 até 2048×2048, upload core; build manifest e guarda de processo/contadores, sem inferir PASS do jogo |
| run-geometry-device.sh | Dez casos do 0025; recusa jogos e para em timeout/mudança dos contadores GPU completos |
| run-bcn-emulated-device.sh | ICD direto, uploads legacy/core/KHR, controle de seis contadores, timeout, recusa jogos; falhas de pixels retornam erro |
| compare-bcn-capability-regression.py | Classifica somente a expansão de seis formatos da prancha tex_bc; exige CAP antes/depois e preserva células nativas, sem substituir o gabarito |
| run-barrier-ab-device.sh | 0027: `vk-geom-probe copy_barrier` por driver (stock, `icd_<x>.so`, `<x>-nopws`), com contadores GPU; não para em hang (o "antes" esperado) |
| run-rdr2-sync-ab-device.sh | Nove controles de submit vazio/dependência; recusa jogos e para em falha/timeout/mudança dos contadores GPU completos |
| gfx11-disasm.py | Leitura parcial de dumps via tabela ACO GFX11; não oracle de ISA |
| run-bcn-layer-ab.sh / run-bcn-hardening-matrix.sh | Testes privados via run-as, isolam layer e param em mudança dos contadores GPU completos |
| compare-bcn-hardening.py | Compara readbacks stock/Quasar; nativos exigem pixels idênticos, não tolerância ampliada do gabarito CPU |
| review-bc123-device.py | BC1 RGB/RGBA, BC2 e BC3 UNORM/sRGB contra Samsung; verifica hashes, APIs de upload, pixels e alpha por operação num laboratório novo; resultados incompletos/recursos ausentes não viram PASS |
| prepare-bcn-layer.ps1 | Replay pinado 20a3411 + 0001; 0002 só com `-ExperimentalHardening`, sem instalar |
| build-geom3-package.ps1 | ICD geom2 + companion BCn opt-in; recusa sobrescrever saída e verifica bytes do ZIP, não é teste GPU nem ativação automática |

```powershell
python quasar/scripts/repository-audit.py --check-navigation --output quasar/build-repository-audit/audit.json
python quasar/scripts/verify-diag-addon.py <mesa-source> <output.json> --addon visual1 --production-count 22
python quasar/scripts/verify-mesa-series.py <mesa-source> <output.json> --through 25
python quasar/scripts/verify-diag-addon.py <mesa-source> <output.json> --addon rdr2-diag2 --production-count 25
```

O verificador padrão permanece na série 0001–0022; visual5 acrescenta as
propostas 0023/0024 e geom2 acrescenta 0025 revisado. Replay estendido 25/109 PASS:
[manifest](../../data/devices/SM-S926B/2026-10-04-geometry-0025-closure-16/replay-geom2.json).
O runner de geometria registra `gpu_info` inteiro e interrompe em erro GPU;
não repetir a bateria no visual5 conhecido por travar, nem
executar com jogos abertos. [Limites](../radv-integration/mesa-26.3-devel/geometry-ngg-only-20261004/README.md).
Cada addon tem ordem/base própria. [Probes](../tools/README.md),
[testes](../tests/README.md), [evidência](../../docs/validation-and-evidence.md).

Helpers de captura/instalação datados usam `QUASAR_ADB_SERIAL` em vez de um número de série no fonte. Definir a variável localmente para o aparelho desejado; os logs integrais ficam privados. A publicação usa derivados separados e hashes de origem.

`publish-investigation-evidence.py SESSION` gera os JSON públicos e
`public/publication.json`, preservando os originais. `--synthetic-logs` exige
revisão prévia dos logs; não usar para capturas de jogos. [Política e escopo](../../docs/validation-and-evidence.md).
