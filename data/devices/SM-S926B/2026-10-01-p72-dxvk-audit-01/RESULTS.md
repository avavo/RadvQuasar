# P7.2 — auditoria Vulkan/DXVK nativa de 64 bits (SM-S926B, 2026-10-01)

**Coleta e reproduções concluídas; compatibilidade P7.2 OPEN.** Dois problemas
de execução encontrados: transform feedback e imagem/texel em compute no
caminho padrão. 32 bits/WoW64 adiados explicitamente pelo usuário.
[Matriz e análise consolidada](../../../../quasar/docs/dxvk-compatibility.md).

Checagem adicional reaberta depois: [ZIP p71e de Soula](../2026-10-01-p71e-package-audit-01/RESULTS.md).
Política foreign-FD/AHB/opaque provada, fix ausente da série, FPS 32-bit não
medido. Não altera os resultados P7.2 nem o ICD desta matriz.

> Atualização posterior: o fix foi integrado no 0017 e seus probes P7.2
> mantiveram os mesmos resultados. O PR #4 confirmou TestD3D x86 55–60 fps
> em auto com p71e original no S721B; ganho atribuído ao fix portado, sem
> fechar TF/imagens ou medir FPS do 0017 no S926B. A fonte original agora
> está disponível como referência. [Escopo vigente](../../../../quasar/docs/p71e-source-review-20261001.md).

## Identidade e integridade

SM-S926B (Galaxy S24 Plus), serial `RQCWC05E23D`, Android 16,
`samsung/e2sxxx/e2s:16/BP4A.251205.006/S926BXXSHDZH3:user/release-keys`.
Execução como `uid=2000(shell)`, SELinux Enforcing, sem root.

- Mesa 26.3.0-devel, upstream `e1f3f372c4a661cd0e71a0cdafc4d469d56ecf35`,
  patches 0001–0016, repo base desta auditoria `5b740715d1fc2601188a5c58bd7e2ee8994cc160`.
- ICD: `aa5c4c96105c228bdab7b4815919211908f57447e154ec05badac36e6abbe16a`.
  As duas cópias de compute têm esse mesmo hash. ICD não foi modificado.
- Probes Android aarch64/API34, NDK r29, clang, `-O2 -Wall -Wextra -Werror`,
  glslang 16.6.0. Fontes próprias novas; `vk-scenes.c` reutilizado por include,
  sem alterar a bateria original. [Manifesto de build](build-manifest.json),
  [identidade/hashes no aparelho](raw/device-identity-and-hashes.txt).
- Probe final: `e31219dcf3d8b9f15fef6990ec1b1f8336f74ec84d51e3124f82a33b286b11b2`;
  coleta final: `47fa0c6a033fb8dd3cdb0257c326621ec8a73583f6b506197c79e54c39a07f25`.

## Coleta — anúncio não é suporte provado

| Campo | Samsung stock | Quasar 0016 |
| --- | --- | --- |
| API física | 1.3.279 | 1.4.363 |
| Extensões de dispositivo enumeradas | 154 | 223 |
| Campos booleanos consultados | 314 | 440 |
| Formatos core consultados | 184 | 184 |
| maxPushConstantsSize | 128 | 256 |
| textureCompressionBC | 0 | 0 |
| transformFeedback / geometryStreams | 1 / 1 | 1 / 1 |
| robustBufferAccess2 / robustImageAccess2 / nullDescriptor | 1 / 1 / 1 | 1 / 1 / 1 |

Todas as extensões expostas foram inventariadas; structs de features disponíveis
no header/registro exato são consultadas individualmente, com gate de extensão
ou versão core. Includes de plataforma, extension-numbered formats e todas as
propriedades de extensões não estão exaustivamente cobertos. Os 184 formatos
são `VkFormat` 1..184, com bits linear/optimal/buffer e consulta sampled 2D +
transfer-dst; não é teste de execução de cada formato. Limites core, queues,
heaps/tipos e propriedades TF/robustness2 também coletados.

[Brutos stock](raw/caps-stock.log) / [Quasar](raw/caps-quasar.log);
[JSON stock](capabilities-stock.json) / [Quasar](capabilities-quasar.json).
Os JSONs classificam anúncio true como `ADVERTISED_BUT_UNVERIFIED`, false como
`UNSUPPORTED`; passes específicos estão em [audit.json](audit.json).

A coleta final enumera extensões de instância e ativa surface/Android
quando disponíveis. Headless não é ativado, evitando a dependência de surface
que o build Quasar não anuncia. Este build não expõe KHR_surface/android_surface/
swapchain; o stock expõe. A coleta exploratória sem extensões está preservada
em `raw/initial-nosurface/`, não é a base do comparador final. A ausência de WSI
nativo não deve ser confundida com a WSI intermediada pelo GameNative.

Requisitos oficiais fixados: DXVK v2.7.1 `c3dd74be6baec53786d4e064a572185b70347a17`
e v3.1.1 `b1a1c99ab52b687cf950d62c88bc2fa316b41663`, além da leitura D3D9/11
v1.10.3 e D3D11 v2.3.1. [Requisitos/probes gerados](requirements-and-probes.md).
BC e WSI impedem tratar o ICD nativo como pronto para DXVK vanilla; não se
deduz uma versão DXVK dos 60 fps históricos do Wrapper.

## Probes finais

`baseline-v3` / `wave64-v3`: nove casos, stock e Quasar, processos separados,
cache desligado, timeout 15 s, saídas e códigos preservados. Wave64 é exigida
nos pipelines robustness; XFB não usa esse controle, e o caso de recursos
já tem local_size=64. Não contar XFB repetido como teste de wave de graphics.

| Caso | Stock padrão | Quasar padrão | Stock wave64 | Quasar wave64 |
| --- | --- | --- | --- | --- |
| xfb | PASS | FAIL | PASS | FAIL |
| xfb_resume | PASS | FAIL | PASS | FAIL |
| robust_buffer | PASS | PASS | PASS | PASS |
| null_buffer | PASS | PASS | PASS | PASS |
| robust_texel | PASS | FAIL | PASS | PASS |
| null_texel | PASS | FAIL | PASS | PASS |
| robust_image | PASS | FAIL | PASS | PASS |
| null_image | PASS | FAIL | PASS | PASS |
| descriptor_array_dynamic | PASS | PASS | PASS | PASS |

Todos os probes reportaram `guard_violations=0`. Isso não converte wrong!=0 em
PASS. Default: stock 9 PASS; Quasar 3 PASS/6 FAIL. Wave64: stock 9 PASS;
Quasar 7 PASS/2 FAIL. Nenhum timeout nos probes finais.

TF: stock captura 8 vértices/128 bytes, resume termina com 12/192 bytes, query
do primeiro draw 8/8. Quasar deixa output em sentinel, contador zero, query
NOT_READY após submit/queue idle (`wrong=33` e `49`). Guardas do buffer de
captura intactas. Resume usa barreira de counter-write → counter-read.

Imagens: 32 grupos de um lane, R32_UINT, imagem 2×1; índices `i-1` cobrem dois
texels válidos e acessos OOB. Modo é push constant no mesmo shader. Quasar
padrão deixa todas as saídas `0xa5a5a5a5` (`wrong=32`); requiredSubgroupSize=64
dá saídas esperadas e zero para OOB/null. Buffer OOB/null passa no padrão e
wave64. Image stores são emitidos mas o writeback de imagem ainda não é
validado; o PASS mede somente os valores lidos e as guardas de buffers.

Recursos: UBO dynamic + SSBO dynamic, quatro SSBOs indexados não uniformemente,
SSBO de saída; offset=256, 64 valores exatos. Args de dispatch indireto via
vkCmdUpdateBuffer, barreira transfer→indirect, dispatch→host readback. Não
exercita runtime-sized arrays, partially bound ou update-after-bind.

### Tentativas exploratórias preservadas

- `raw/exits-launch-permission-error.txt`: primeira execução antes de chmod,
  exit=126; **não é execução na GPU**.
- Logs de raiz `raw/xfb*-quasar.log` usavam query WAIT e terminaram por timeout.
  A versão finita confirmou submit completo + query NOT_READY; não atribuir
  esses timeouts a um hang de GPU.
- `baseline`/`wave64`: oito casos; `baseline-v2`/`wave64-v2`: nove casos,
  versões anteriores do probe. Repetem os mesmos defeitos. A matriz acima usa
  exclusivamente v3, construída pelo script versionado.
- `raw/wave-isolation/`: modo constante, cache off, default FAIL/64 PASS.
  Não houve dump útil de disassembly nessa tentativa; não apresentar um
  encoding exato como descoberto.

## Regressão

| Comparação | Resultado | Evidência |
| --- | --- | --- |
| Quasar 0016 atual × stock | **210/220**, mesmas dez diferenças históricas | [comparação](level1-comparison.md) |
| Quasar anterior 0001–0015 × Quasar 0016 atual | **220/220** | [comparação](previous-icd-comparison.md) |
| stock × segunda passada stock | **220/220** | [comparação](stock-repeat-comparison.md) |
| Triângulo stock / Quasar | **10/10 / 10/10**, wrong=0, guard=0 | [logs](raw/regression/triangle/) |
| ABI original | **pass=9 unsupported=3 fail=0** | [log](raw/compute-abi.log) |
| P6 original | **pass=35 unsupported=2 fail=0** | [log](raw/compute-p6.log) |

**220/220 do 0016 é contra o ICD anterior, não contra o stock.**
57 cenas: 52 DONE e 5 SKIP (exit=3) por capacidades ausentes nos dois drivers.
Dados `.bin` ficam no aparelho/scratch, não no Git. Todos os 660 readbacks das
três coortes novas têm tamanho/hash em [level1-readback-hashes.json](level1-readback-hashes.json),
e os logs das 171 execuções ficam em `raw/level1/`. A comparação com o ICD
anterior usa a coorte preservada `p71b` da confirmação anterior.

## Reprodução

Build local (Mesa aplicado em `$MesaSource`):

```powershell
& quasar/scripts/build-p72-audit.ps1 -MesaSource $MesaSource
```

O script gera os campos a partir de vk.xml/header exatos e compila os dois
probes e shaders, emitindo um manifesto; também compila o probe de política
p71e da checagem adicional. Enviar o executável de coleta,
`vk-dxvk-probe`, os sete `.spv` e `run-p72-device.sh` para um diretório novo em
`/data/local/tmp/`. Nenhum comando modifica o driver do sistema.

```sh
chmod 755 vk-capability-audit
./vk-capability-audit system > raw/caps-stock.log
./vk-capability-audit /data/local/tmp/quasar-p71b/icd_p71b_0016.so > raw/caps-quasar.log
MESA_SHADER_CACHE_DISABLE=true sh run-p72-device.sh /data/local/tmp/quasar-p71b/icd_p71b_0016.so baseline-v3
QUASAR_PROBE_WAVE64=1 MESA_SHADER_CACHE_DISABLE=true sh run-p72-device.sh /data/local/tmp/quasar-p71b/icd_p71b_0016.so wave64-v3
```

Criar `raw/` antes das duas redireções. Labels existentes são recusados pelo
runner para não sobrescrever evidência. Para controles gráficos, o script
`run-p72-regression-device.sh <P7.1b-dir> <fresh-output-dir>` usa os binários e
shaders já confirmados. ABI/P6: scripts originais, com diretório
`/data/local/tmp/quasar-p71b/compute`, serial e caminho do adb.

Depois de pull, executar:

```text
python quasar/scripts/analyze-p72-audit.py <raw> <DXVK-clone-with-tags> <vk.xml> <vulkan_core.h> <report-dir>
python quasar/scripts/summarize-p72-regression.py <build-with-p72-scene-directories> <report-dir>
python quasar/tests/test_p72_audit.py
```

O primeiro exige tags v2.7.1/v3.1.1 no clone oficial, não arquivos soltos
sem origem. Fonte e build da série anterior estão no relatório
[P7.1b/0016](../2026-10-01-p71b-confirm-01/RESULTS.md).

## O que falta

Corrigir/provar TF; isolar ISA/config de imagem compute por wave; medir
image-store, GS/tess, descriptor edge cases e sync/pipeline extensions que
DXVK efetivamente utiliza; identificar DXVK/Wrapper carregados e rodar workloads
64-bit DX9/10/11 no S926B; CTS focado. Não havia S721B conectado, portanto não
se reivindica nova validação nele. 32-bit/imported-memory não é critério desta
etapa. Não declarar P7.2 PASS nem iniciar expansão do compilador com esses
achados ainda abertos.

Workspace usado: `C:\Users\usuario\Documents\Quasar`. O caminho antigo
`C:\Users\usuario\Documents\ChatGPT\quasar` não existia nesta sessão;
não se reivindica sincronização de uma segunda cópia ausente.

Atualização posterior, P71f: o caminho antigo foi restaurado como junction
para o workspace canônico. [Estado vigente e fix 0017](../2026-10-01-p71f-memory-fix-01/RESULTS.md).
