# Extensões / extensions3 — 2026-10-06

## Estado vigente da rodada

Revisão final do replay encontrou `radv_pipeline.h` omitido do patch0041,
embora presente no binário testado. O hunk foi incluído, e a cobertura do
verificador agora recusa inputs tracked de build modificados fora dos patches;
o gerador de delta inclui esses paths automaticamente. Replays corrigidos:
extensions2 **38/114**, extensions3 **39/114**. O binário/pacote não mudou:
o header já tinha sido compilado. Os manifests iniciais incompletos foram
preservados com sufixo `-incomplete-header`; não são provas de replay completo.
Teste host específico impede a repetição dessa omissão.
O empacotador também exige cobertura tracked, hashes atuais de todos os
patches e presença do header no replay. Controle negativo com replay antigo
recusado sem criar output; [log](raw/rejected-old-replay.log).
Reempacotamento com replay corrigido confirmou as três entradas byte-exatas
ao ZIP do PC: [equivalência](guarded-package-equivalence.json). Nenhum artifact
entregue foi sobrescrito para esta revisão de reprodutibilidade.

**extensions3 = perf-restored + 0040/0041/0042**, 39 patches/114 arquivos
replay PASS. Baseline ativo e artifacts perf-restored preservados;
0030–0032/BCn/ASTC e addons continuam fora. O pedido posterior de aproximadamente
20 acréscimos reais foi auditado, **mas não atingido**. Três implementados;
[triagem de 20 candidatos e rota Wrapper](../../../../quasar/docs/vulkan-extension-expansion.md).

| Verificação final disponível | Resultado / limite |
| --- | --- |
| Enumeração ICD direto | 223→226 device, 8 instance, API1.4.363; somente EXT_debug_marker, EXT_pipeline_properties e NV_fragment_shader_barycentric adicionadas |
| Campos auditados | Todos os anteriores iguais; única feature nova `pipelinePropertiesIdentifier=1`. [Delta](delta-direct-extensions3.json) |
| Barycentric / stock KHR, perf-restored KHR, extensions3 KHR e NV | Quatro modos por rota: perspectiva, sem perspectiva, interpolação manual e acesso dinâmico per-vertex. Cada execução: 1024 pixels, wrong=0, guard_violations=0; contadores GPU inalterados |
| Regressão gráfica / perf-restored e extensions3 | 57 cenas por build; 52 DONE, cinco SKIP iguais (D24 e MSAA8), exit/counters sem falha. **Comparação pixel a pixel pendente**: resultados completos estão no aparelho |
| Host | 128/128 PASS = 99 anteriores + 29 contratos/fixtures de auditoria. Não substituem execução GPU |
| Replay/build/package | 39/114 PASS; build Android PASS; ELF64 AArch64, três entradas ZIP conferidas |
| Wrapper / extensions3 e reexecução final das APIs CPU | INCOMPLETE: ADB desconectou antes desses controles. Extensions2 já tem ambas as APIs provadas direto/Wrapper; não transferir automaticamente como teste da build final |
| Cuphead / extensions3, FPS, CTS | NOT TESTED. Baseline continua perf-restored, com título/tutorial limpos capturados e gameplay correto relatado na sessão anterior |

Logs locais preservados: [barycentric](raw/barycentric-ab-02.log),
[runner das 114 cenas](raw/graphics-regression-device-02.log),
[host](raw/all-host-regression3.log), [build](raw/build-extensions3.log),
[enumeração direta final](raw/direct-extensions3.log).
O runner confere `/sys/kernel/gpu/gpu_info` antes/depois de cada caso,
interrompe na primeira diferença e recusa jogos abertos. O usuário encerrou
o Cuphead antes das sondas. Nenhum jogo foi encerrado pelo agente.

**Não afirmar readbacks byte-exatos com Samsung/perf-restored ainda.** A
sonda barycentric usa um oracle analítico independente (tolerância 0,00002),
verifica finitude e guards de 256 bytes em cada borda. Os quatro binários
de readback e a matriz gráfica completa ficaram no app privado:
`cache/quasar-extension-audit-20261006-01/{barycentric-ab-02,graphics-regression-02}`.
Copiar e comparar com `compare-scenes.py` quando o ADB voltar; não mudar
gabaritos nem sobrepor os diretórios de evidência.

`barycentric-ab-01` foi interrompido por arquivo do controle ausente, após
stock PASS; não foi hang. O controle foi recuperado do ZIP PC com hashes
originais conferidos, e `barycentric-ab-02` completou as quatro rotas.
`graphics-regression-01` parou por expressão grep incompatível no runner,
após a primeira cena PASS; `-E` corrigiu o runner e a execução nova 02
completou todas as cenas. Não são falhas GPU nem fix de driver.

Pacote em Downloads **PC**, não enviado/selecionado no celular:
`AMD_RADV_Quasar_v0.2.5_extensions3.zip`, 4.212.368 bytes,
SHA256 `d5d3b8780b81da337e06e71c3a36f400c1c462e15d6b07efd1d1eaac20d7d658`.
SO strip 18.267.504 bytes,
SHA256 `a263bc7e216d3905af7162a8e67ef7d5c852262fc3d73e7cb7e9c85e3cebd440`.
[Replay](replay-extensions3.json) · [manifest do pacote](package-extensions3-manifest.json).
O campo `gpu_tested=false` do manifest gerado é conservador e não foi
reescrito retrospectivamente; as provas GPU e limites estão nesta seção.

Inventário do registry pinado: [435 entradas device, anúncio ≠ execução](registry-inventory-baseline.json).
23 nomes só no ICD e sete WSI só no Wrapper. `ANDROID_native_buffer` é
interface privada do loader, não deve inflar o número de extensões públicas.
Não prometer 226→229 na UI: critério da UI e filtragem por launcher continuam OPEN.

Pendências delimitadas: recuperar/validar readbacks; enumeração/API/execução
NV final pelo Wrapper; Cuphead no candidato; ampliar as implementações reais
sem retirar gates de firmware/ISA ou reativar BCn/ASTC retirados.
Mirror ChatGPT/quasar é junction da pasta canônica. Nenhum commit/push novo
realizado nesta rodada; main/origin continuam no baseline documentado.

## Etapa anterior preservada — extensions2

Pedido: maximizar extensões úteis com suporte real, preservando o Cuphead
correto. Controle: perf-restored, main `13ae3b4b7`, Mesa 26.3.0-devel sobre
`e1f3f372c4a661cd0e71a0cdafc4d469d56ecf35`. Nenhum jogo foi encerrado,
configuração do launcher alterada ou workload GPU concorrente submetido.

## Resultado e classificação

- **PROVEN CPU/API:** 0040 debug-marker e 0041 pipeline-properties; controles
  negativos e positivos executados no S926B. Não são só anúncios adicionados.
- **PROVEN enumeração:** +2 device extensions direto e via Wrapper, API
  1.4.363 intacta. Todos os campos anteriores de features/limites/memória/
  filas/formatos consultados são idênticos. A única feature nova é
  `pipelinePropertiesIdentifier=1`.
- **SUPPORTED por fonte:** mecanismos/gates do Mesa e filtro do Wrapper local.
- **OPEN:** causa exata da diferença da contagem 226 da UI; demais recursos
  não implementados/não provados. Não afirmar interface 226→228.
- **NOT TESTED:** renderização/jogos/CTS/GPU do candidato. Perf-restored
  continua ativo; não transformar consulta de pipeline RT em prova de RT.

| Sonda de enumeração | Antes | Depois | Instance |
| --- | --- | --- | --- |
| ICD direto | 223 | 225 | 8 |
| Wrapper instalado | 207 | 209 | 24 |

[Delta direto](delta-direct.json), [delta Wrapper](delta-wrapper.json),
[listas completas](raw/direct-extensions2.log) e [Wrapper](raw/wrapper-extensions2.log).
O comparator recusa retirada, specVersion alterado e qualquer mudança fora
dos dois nomes e da feature explicitamente esperada, incluindo limites.

## Provas executadas

| Controle / caso | Resultado |
| --- | --- |
| Perf-restored / debug-marker ausente | `VK_ERROR_EXTENSION_NOT_PRESENT`, PASS |
| Extensions2 / debug-marker, direto e Wrapper | Nomes=32, tags=32, CBs primary/secondary=64, nested/insert/end/reset, PASS |
| Perf-restored / pipeline-properties ausente | `VK_ERROR_EXTENSION_NOT_PRESENT`, PASS |
| Extensions2 / pipeline-properties, direto e Wrapper | Compute=8, graphics=8, GPL vertex-input=8, RT=8; IDs distintos/não nulos, threaded_queries=4096, guards=0, PASS |
| Pipeline-properties / RADV_DEBUG=nocache | Mesma matriz e consultas PASS, sem cache hits no log |
| Replay extensions2 | 38 patches / 114 arquivos, PASS |
| Build Android | 91/91, PASS; probes clang C11 `-Wall -Wextra -Werror` e GLSL Vulkan1.2 compilados |
| Host | 99 contratos/fundamentais anteriores + 17 novos = 116/116 PASS |
| Pacote | ELF64/AArch64 strip, 3 entradas ZIP, bytes/hashes iguais, PASS |

**gpu_submits=0 em todas as sondas novas.** Pipelines criados e consultados,
mas não desenhados, dispatched ou traced. Identificador é metadata do objeto
durante sua vida útil, não chave canônica de cache/shader entre processos.
O 0041 só gera IDs quando o aplicativo habilita o feature; cresce 16 bytes
no struct interno de pipeline. Shaders, PM4, BCn/ASTC, descriptors, estado
gráfico, sincronização, FEX e contêiner não foram alterados.

`MESA_SHADER_CACHE_DISABLE=true` sozinho ainda mostrou hits internos na
sonda e **não** foi usado como prova de ausência de cache. Repetição com
`RADV_DEBUG=nocache` é o controle sem hits registrado acima.

Logs: [debug direto](raw/debug-marker-extensions2.log),
[debug Wrapper](raw/debug-marker-wrapper-extensions2.log),
[pipelines direto](raw/pipeline-properties-candidate.log),
[pipelines Wrapper](raw/pipeline-properties-wrapper-candidate.log),
[nocache](raw/pipeline-properties-radv-nocache.log),
[host](raw/all-host-regression.log), [build](raw/build-extensions2.log).

## Composição, entrega e preservação

**extensions2 = 0001–0029 + 0033–0041**; exclui 0030–0032 e addons.
0040 foi primeiro isolado como extensions1 (37/113); 0041 só depois.
[Replay final](replay-extensions2.json) · [manifest](package-manifest.json).

ZIP `AMD_RADV_Quasar_v0.2.5_extensions2.zip`, 4.394.508 bytes,
SHA256 `cc7f5cabb343f26e423be0026a21a62488a8325249a1ad0eddd5bd5804ea6bb0`.
SO strip 18.267.504 bytes,
SHA256 `e2d82c065dae1441fdb36e990868a6a26a1f12bfe86ea404f9e1221741fd8046`.
Entregue em Downloads PC e `/sdcard/Download`, hash conferido. Não selecionado
no launcher. Baseline ZIP/SO e active-profile não sobrescritos.
O manifest é do build e mantém `gpu_tested=false`, coerente com CPU/API.
Mirror ChatGPT/quasar é junction da pasta canônica, sem divergência física.

## Reprodução sem jogo/GPU

[Probes](../../../../quasar/tools/vk-debug-marker-probe.c) e
[pipeline properties](../../../../quasar/tools/vk-pipeline-properties-probe.c)
compilados com NDK r29/android34, includes do Mesa pinado, `-ldl` e
`-pthread` para o segundo. Compilar os quatro shaders
`quasar/tests/graphics/pipeline-properties.{comp,vert,frag,rgen}` com glslang
`-V --target-env vulkan1.2`. Nenhum shader é executado por essas sondas.

```text
vk-debug-marker-probe <icd.so|system> <present|absent>
vk-pipeline-properties-probe <icd.so|system> absent
vk-pipeline-properties-probe <icd.so|system> present <comp.spv> <vert.spv> <frag.spv> <rgen.spv>
```

Via `system`, usar o mesmo loader/Wrapper e adrenotools do launcher em um
processo filho, sem mudar a seleção global. Auditoria de capabilities usa
o gerador de campos do registry/header pinado; anúncio não é prova de execução.

## Próxima utilidade de compatibilidade

Priorizar alias NV de fragment barycentric sobre o KHR já anunciado, com
NV/KHR readback/guards no 940; estudar interoperabilidade dos nomes filtrados
sem reconstruir a rota BCn defeituosa. Mesh/WMMA/vídeo/protected/layouts
permanecem nos gates, não habilitados por semelhança de gfx_level.
[Matriz e contratos primários](../../../../quasar/docs/vulkan-extensions.md).
