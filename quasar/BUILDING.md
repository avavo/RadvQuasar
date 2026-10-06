# Quasar — build e validação

## Perfil ativo — perf-restored (2026-10-06)

Usar [perf-restored](../packages/quasar940-adrenotools/perf-restored/README.md):
0001–0029 + 0033–0039, sem BCn/ASTC 0030–0032 ou addons. Verificar com
`scripts/verify-mesa-series.py --profile perf-restored` antes de empacotar;
`scripts/build-astc-package.ps1` assume `perf-restored` por padrão.
Não usar `--through 39` para essa combinação: incluiria os patches retirados.
Replay 36/113 e build 163/163 PASS; Cuphead título limpo confirmado em screenshot
e driver carregado confirmado em maps. Regressão nativa desta combinação não
executada com o jogo aberto. Guias abaixo são reproduções históricas.

Código ativo em `quasar/`; os comandos abaixo relativos ao módulo devem ser
executados a partir dessa pasta. Builds e relatórios datados mantêm seus nomes
históricos em `../archive/radv-xclipse940/build-*` e `../data/devices/`.
O cache Mesa ativo é `deps-nir-20260907`; outro par source/build pode ser
selecionado por `-MesaSource`, `-MesaArchive` e `-MesaBuild`. O NDK padrão é
`C:\Users\usuario\android-ndk-r29` via `$env:USERPROFILE/android-ndk-r29`.
Novos outputs e relatórios devem sempre usar nomes inéditos.

## Build de teste mais recente — v0.2.5-geom2

Atualizado em 2026-10-04. [Pacote geom2](../packages/quasar940-adrenotools/geom2/README.md)
= visual5 abaixo + [0025](radv-integration/mesa-26.3-devel/geometry-ngg-only-20261004/README.md).
Aplicar o 0025 **depois** de 0023/0024, sem diag6/visual1–4; compilar com as
mesmas opções e empacotar com o `meta.json` do geom2. O 0025 revisado acrescenta
alinhamento de 8 bytes ao ring ESGS no 940; não reaplicar o patch inteiro sobre geom1.

O replay estendido da lista `SERIES` de `scripts/verify-mesa-series.py` com
0023, 0024 e 0025, nessa ordem, deu **25 patches/109 arquivos PASS**:
[manifest](../data/devices/SM-S926B/2026-10-04-geometry-0025-closure-16/replay-geom2.json).
O comando padrão continua verificando somente os 22 consolidados; não deve
ser usado sem extensão para aprovar uma fonte que contém 0025:

```powershell
python quasar/scripts/verify-mesa-series.py <mesa-source> <output.json> --through 25
```

Comando a partir da raiz do repositório; não exige alteração manual de `SERIES`.
Fonte conferida nesta máquina: `Temp/quasar-external-refs/mesa263-visual5-src`;
build associado: `build-mesa263-visual5`. O cache `mesa263-p71b-src` ainda
contém diagnósticos, não representa o geom2.

Sondas DXVK 9/9, geometria 10/10; 220/220 contra Quasar 0019. Jogos/FPS locais
**NOT TESTED nesta rodada**; RDR2 externo FAIL/OPEN. Dois streams e tess+GS grande passam em wave32.
Vulkan 1.4.363 medido; 227 extensões OPEN: 223 ICD / 209 Wrapper Ludashi.
`RADV_XCLIPSE_GE_WAVE64=1` é A/B e pode restaurar hang, não fallback seguro.

## Build validado no Cuphead — v0.2.3 / visual5 (0022 + 0023 + 0024)

Pacote: [visual5](../packages/quasar940-adrenotools/visual5/README.md).

1. Worktree limpo no commit base `e1f3f372`, com `core.autocrlf=false`.
2. Aplicar a série `0001–0022` na ordem de `scripts/verify-mesa-series.py`
   (`--recount` no 0014; copiar `radv_xclipse_ctxinit_940.h` depois do 0002).
3. Aplicar em seguida
   [`fix-hang-940-20261003/0023-xclipse940-hang-wa.patch`](radv-integration/mesa-26.3-devel/fix-hang-940-20261003/README.md)
   e
   [`wrapper-driver-id-20261003/0024-xclipse-wrapper-samsung-driver-id.patch`](radv-integration/mesa-26.3-devel/wrapper-driver-id-20261003/README.md).
4. Conferir com o verificador estendido (`--through 24`): o replay deve dar
   24 patches PASS. O manifest da entrega está em
   [`replay-visual5.json`](../data/devices/SM-S926B/2026-10-03-cuphead-bcn-layer-14/replay-visual5.json).
5. Usar as mesmas opções `meson setup` da produção ([build-manifest](../data/devices/SM-S926B/2026-10-01-p71b-confirm-01/raw/build-info/build-manifest.txt)), copiar
   `subprojects/packagecache` para não baixar de novo, e rodar
   `ninja src/amd/vulkan/libvulkan_radeon.so`.
6. Gerar o SO de entrega com `llvm-strip --strip-unneeded`. O ZIP leva `meta.json` e
   `vulkan.quasar.so` na raiz.

O SO entregue tem sha256 `2e6548e0…5b4ea0c`. O log do driver confirma
`radv: Xclipse 940 driverID=samsung (Wrapper loaded…)` sob o Wrapper e `driverID=radv`
nos testes diretos; também imprime `hang workaround mode=1`.

## Build diagnóstico histórico — diag6-hang, separado da produção22

> Base dos pacotes de diagnóstico visual1–visual4 (bisseção do Cuphead, concluída). Para
> uso, ver o visual5 acima.

Cuphead0022 falhou; este pacote é instrumentação, não fix.
Aplicar diag3 + observerdiag5 + `memsync-diag6-20261002/gpu-submit-report.patch`.
`verify-diag-addon.py <mesa> <fresh.json> --addon diag6-hang --production-count 22`
faz replay22+3/112. Default liga HANG/NO_UMR: serializa submits/aborta no hang;
não comparar FPS/estabilidade como se fosse produção. Fonte/build atuais foram
restaurados à produção22 e rebuild do SO é byte-identical ao0022 anterior.

`run-gpu-report-device.sh <fresh-dir>` exige SO, logger selftest, vertex/stall,
vkscenes/image-memory e SPIR-V; recusa Cuphead/GTA por COMM, limita cada caso45s,
para em erro/novo counter de GPU. Snapshot não-hang positivo usa
QUASAR_DIAG_SNAPSHOT_CS=1 (não usar no jogo); dependência finita só usa
QUASAR_DIAG_GPU_TRACE=0 explicitamente naquele controle.
Os runners vertex/regression agora respeitam QUASAR_DIAG fornecido, default0.
`verify-gpu-report-controls.py <pulled-dir> <fresh.json>` valida artefatos,
readbacks/counters, sem inferir hang real ou fix de jogo.
Logger: `verify-diag-logger.py <on> <off> <logcat> <fresh.json> --profile memsync --record-file <full-recorder>`:
403 eventos completos/384tail/16faults; defaults históricos256/8 preservados.
Coletor/parser reconhecem banners diag3/diag4/diag5/diag6/diag7, sem prefix matches.

Native controls/220/AHB/memória PASS, GTO215 estável,39 testes host PASS.
ZIP **AMD_RADV_Quasar_v0.2.2_diag6.zip** no Download do telefone, hash conferido;
Cuphead/GTA agora TESTED: progresso sem hang nas capturas e relato favorável
no Ludashi; GameNative também sem hang na captura, rodada concluída pelo usuário.
Fix de produção não provado, relatório de hang real não exercitado.
HANG também altera batch/chaining/mutex. Source proof/restored hash e controle
split-only host replay (ainda não compilado/GPU testado) registrados nos
[limites atuais](../data/devices/SM-S926B/2026-10-02-gpu-report-12/RESULTS.md).
Seções seguintes preservam instruções/resultados históricos.

## Build diagnóstico diag2 — separado da produção 0019

O coletor também aceita `-Package com.ludashi.benchmark`; nesse caso não
tenta o Wine log público do GameNative, salvo `-WineLog <path>` explícito.
Resumo offline dos jogos: `scripts/summarize-winlator-log.py <logcat> <out.json>`.
[Evidência vigente e novos ZIPs](../data/devices/SM-S926B/2026-10-01-cuphead-pool-06/RESULTS.md).

Série de produção **0001–0019**. O [addon diag2](radv-integration/mesa-26.3-devel/gta-diag2-20261001/README.md)
é aplicado depois, apenas para o ZIP Quasar-v0.1.9-diag2. Replay:
`scripts/verify-diag-addon.py <mesa> <fresh.json> --addon diag2`, 19+1/107 PASS.
Sem o argumento, o verificador mantém a série histórica diag1/18+1.
O verificador normal é somente para a árvore sem addon. O cache externo
mesa263-p71b-src/build-mesa263-p71b desta máquina agora contém **diag2**.
Manter essa distinção antes de novos builds de produção.

NDK/API/opções Mesa anteriores preservados; build incremental final sem
warnings C/link. Regeneração Meson teve avisos de ambiente/cross e precisou
Mako/PyYAML/MarkupSafe no output local ignorado `build-gta-diag1-20261001/python-deps`.
Adicionar esse diretório ao PYTHONPATH junto ao build-deps anterior e usar
o Ninja nativo em `build-deps/ninja/data/bin/ninja.exe`, não seu launcher Python.
Selftest anterior diag1 no S926B PASS, só CPU; Cuphead diag1 posteriormente
FAIL com syncobj timeout. Diag2 só muda o banner do addon, além da base 0019;
compilação/replay/parser/ZIP PASS, **execução GPU diag2 NOT TESTED** nesta entrega.
23 testes host PASS. Não confundir regressão 0019 puro com prova do addon.

## Snapshot histórico — série 0001–0022

Fonte/build externos **0001–0022 sem addons**, replay22/104 PASS; rebuild
produz o mesmo SO stripped. Metadata0022 em `../packages/quasar940-adrenotools/0022/`.
GPL/dynamic vertex input A/B corrigido, 220/220/AHB14/14/imports/memória preservados.
Cuphead0022 TESTED / FAIL, GTO214→215/GPF0; GTA0022 NOT TESTED. Hang não resolvido.
Diag5-prolog é separado,
build/replay22+2/112 PASS, device/GPU/game NOT TESTED por ADB desconectado.
ADB depois reconectou; ZIP0022 puro no Download do PC e telefone, hash conferido.
Diag5 só no PC, aguardando controles. Fonte/build permanecem produção22.
`verify-diag-addon.py <mesa> <fresh.json> --addon diag5-prolog --production-count 22`
exige essa base; defaults históricos de outros addons preservados.

Probe novo: `scripts/build-vertex-stall-probe.ps1 -Output <fresh>`;
`run-vertex-stall-device.sh <dir> <ICD|system> <fresh-label>`: static, GPL e dynamic,
stride32/0 e36/4, 1/512 draws. `verify-vertex-prolog.py <raw/vertex> <fresh.json>`
verifica esta rodada A/B. `run-vertex-regression-device.sh <fresh-dir>` roda
triângulos/imports/AHB/memória/220 readbacks com checks de COMM/counters.
`build-bcn-pattern-probe.ps1 -Output <fresh>` compila o probe exploratório BCn;
raw/device desse rebuild ainda pendentes, não confundir com a execução anterior.
[Resultados atuais](../data/devices/SM-S926B/2026-10-02-vertex-prolog-11/RESULTS.md).

O trecho abaixo preserva o snapshot0021 anterior ao novo fix.

Atualização vigente: fonte/build externos contêm **0001–0021 sem addons**,
replay 21/104 PASS. 0021 honra `no_delay_alu` nos dois passes ACO.
`scripts/verify-mesa-series.py <mesa> <fresh.json>` verifica produção atual.
Verificador de addons mantém default histórico 19; `--production-count 21`
seleciona a base de replay, não cria nova metadata/banner diagnóstico.
Metadata de produção: `../packages/quasar940-adrenotools/0021/meta.json`;
ZIP contém apenas `meta.json` e `vulkan.quasar.so` na raiz, ELF64/AArch64/API34.
Build nesta máquina usa o mesmo Ninja/NDK/PYTHONPATH histórico descrito acima.
Cuphead 0020 e 0021 FAIL; 0021 nativamente validado mas hang/visual continuam.
0021 hash real conferido no jogo; GTA0021 NOT TESTED.
[Hashes/reprodução](../data/devices/SM-S926B/2026-10-02-visual-delay-10/RESULTS.md).

Probe novo: `scripts/build-image-layout-probe.ps1 -Output <fresh>`;
`scripts/run-image-layout-device.sh <dir> <ICD|system> <fresh-label>` no Android.
Wrapper: `PREFIX=<imagefs/usr> NATIVE_LIBRARY_DIR=<hooks> sh
run-wrapper-image-layout-device.sh <app-dir> <ICD-absolute|stock> <fresh-label>`.
O launcher do probe faz preload do libcrypto **do sistema só nesse processo**,
evitando conflito OpenSSL3/BoringSSL do harness, sem editar launcher/bibliotecas.
`scripts/verify-image-layout.py <logs> <fresh.json> [--wrapper]` exige sete
casos/89 readbacks, zero erros/guardas, counters estáveis e camada ativa quando
Wrapper. AHB: `run-ahb-layout-device.sh`, quatro tamanhos/t3+t4/3 frames.
Não executar probes enquanto Cuphead/GTA estiver aberto; runners recusam COMM
do jogo, limites 30–45 s e param ao mudar contador de erro GPU.
Não repetir indiscriminadamente casos conhecidos por travar daquelas builds.
XFB foi corrigido no subconjunto do 0025; esta seção descreve o estado anterior.
Logs completos/env privados ficam ignorados;
somente resumo/whitelist/excertos escopados versionados.

Os parágrafos seguintes são snapshots anteriores ao 0021.

Atualização 2026-10-02: a árvore externa e o build agora contêm **produção
0001–0020 sem addon**, replay 20/103 PASS. 0020 corrige o guard VOPD no ACO,
sete casos compute padrão/wave64 PASS, regressões preservadas. ZIP 0.2.0
em Downloads/Download do S926B; jogos NOT TESTED. Os trechos acima e o
detalhe de 0019 abaixo são históricos. `verify-diag-addon.py` mantém 19 por
default (diag1 usa 18); `--production-count 20` exige uma árvore com 0020
e o addon escolhido. [Resultados](../data/devices/SM-S926B/2026-10-02-vopd-fix-09/RESULTS.md).

O ICD atual (`0019`; Nível 2 histórico medido antes do 0017) é o Mesa oficial
`e1f3f372c4a661cd0e71a0cdafc4d469d56ecf35` mais a série de patches de
[`radv-integration/mesa-26.3-devel/`](radv-integration/mesa-26.3-devel/README.md).
Os comandos exatos de aplicação estão nesse README; dois detalhes que
quebram o build se esquecidos:

- `radv_xclipse_ctxinit_940.h` não vem no 0002: copiar o de
  `p63-in-progress-20260922/` para `src/amd/vulkan/` antes do 0003;
- o 0014 só aplica com `git apply --recount`.

O 0019 corrige retorno de esgotamento/cleanup/arena de descriptor pools.
Replay 19/102 PASS; 220/220 contra 0018, 210/220 stock, AHB/imports/triângulos
PASS. Wrapper + BCn explícito: 40 readbacks/4 rodadas/256 MiB extras corretos.
Build dos probes: `scripts/build-image-memory-probe.ps1 -Output <novo>`;
runners de imagens, Wrapper e regressão em `scripts/run-*-device.sh`.
Não executar probes concorrentes a jogos nem continuar após erro GPU.
GPU/gameplay diag2 e correção visual/hang **NOT TESTED** nesta entrega.
[Fonte, ambiente, manifests e limites](../data/devices/SM-S926B/2026-10-01-cuphead-pool-06/RESULTS.md).

Histórico 0018: propaga a janela GPU 32-bit aos imports FD no 940. 18 patches/100
arquivos no replay, regressão 220/220 contra 0017. Probe e comandos em
[0018](radv-integration/mesa-26.3-devel/gta-import-va32-20261001/README.md).
Pacote stripped 0.1.8 separado em Downloads; não é fix de GTA comprovado.

O 0017 adiciona a política de memória p71e, sem reverter RMILAYOUT. Após
compilar Mesa, `scripts/build-p71f-probes.ps1 -MesaSource <src> -MesaBuild <build>`
gera probes com warnings-as-errors, manifesto e ZIP adrenotools stripped.
`scripts/verify-mesa-series.py <src> <out.json>` confere a série inteira sobre
a base, inclusive normalização Windows e a cópia ctx-init. Testes/evidência:
[`P71f`](../data/devices/SM-S926B/2026-10-01-p71f-memory-fix-01/RESULTS.md).
FPS do 0017 / auto real do Wrapper no S926B não medidos. O p71e original
foi confirmado depois no S721B (TestD3D x86 55–60 fps em auto). Seu diff
publicado no PR #4 é **referência, não parte da série**; manter o 0017 e
RMILAYOUT=1. [Revisão e escopo](docs/p71e-source-review-20261001.md).

Para build incremental nesta rodada, Meson 1.12.1 e Ninja 1.11.1.1 foram
restaurados em `Temp/quasar-p71e-audit-20261001/build-deps` (runtime Python
não os disponibilizava). Exportar `PYTHONPATH=<build-deps>` e
`NINJA=<build-deps>/ninja/data/bin/ninja.exe`; manter os cross/build flags
abaixo. A recompilação final do 0017 terminou sem warnings.

Opções de meson: as de `scripts/build-jim-radv-reference.ps1`, mais
`-Dlibdrm:default_library=static -Dexpat:default_library=static
-Dzlib:default_library=static -Db_ndebug=true`. Sem as estáticas o ICD não
carrega no aparelho (`libdrm_amdgpu.so` ausente); sem `b_ndebug` aborta em
asserts no `vkCreateInstance`. Atenção: `b_ndebug=true` também remove o
`assert` de limite do `ac_pm4`, e foi isso que escondeu o overflow do
preâmbulo até P6.9e — o 0011 imprime em stderr
`amdgpu: Xclipse graphics preamble N/M PM4 dwords` e avisa se `N > M`.

Em 2026-10-01 a série foi compilada do zero nesta máquina, com o Mesa limpo e
os subprojetos baixados pelo meson: 832/832 ações, 0 warnings. O comando
exato e os hashes estão em
`data/devices/SM-S926B/2026-10-01-p71b-confirm-01/raw/build-info/build-manifest.txt`.
Nesta máquina: NDK em `C:\Users\usuario\android-ndk-r29`, glslang em
`C:\Users\usuario\tools\glslang-16.6.0\bin`, meson/ninja/mako no runtime Python
`C:\Users\usuario\.cache\codex-runtimes\codex-primary-runtime\dependencies\python`
(exportar `NINJA=<...>\Scripts\ninja.exe`, porque a string de versão do ninja do
pip confunde a detecção do meson).

Scripts Windows usados para os ICDs de P6.9c em diante (NDK r29, meson
1.12.1, glslang 16.6.0, sem git; a árvore Mesa já com a série aplicada):

- `radv-integration/mesa-26.3-devel/p69c-register-layout-20260927/build-p69c-windows.ps1 -Root <dir>`:
  build completo de duas variantes (`icd_ref`, `icd_p69c`) e do `vktri`;
  toca os arquivos trocados para o ninja não reaproveitar objetos da outra
  variante;
- `radv-integration/mesa-26.3-devel/p70-level1-20260927/build-icd.ps1 -Name <x>`:
  build incremental que gera `out/icd_<x>.so` e imprime o SHA-256. A raiz
  `C:\Users\marik\qbuild` está fixa no script; ajuste em outra máquina.

Harnesses e comparação (compilados com o NDK como `tools/vk-triangle-offscreen.c`,
`aarch64-linux-android34-clang ... -ldl`):

| Ferramenta | Uso |
| --- | --- |
| `tools/vk-triangle-offscreen.c` | triângulo com readback guardado; `QUASAR_BIG_TRIANGLE`, `QUASAR_QUERY_PROBE`, `QUASAR_CAPTURE_DIR`, … |
| `tools/vk-scenes.c` | Nível 1: `vkscenes <icd.so\|system> <spv_dir> <out_dir> <cena>`, `vkscenes list`; shaders em `tests/graphics/scenes/` |
| `tools/vk-triangle-context-matrix.c` | eixo de vida útil de `VkDevice` (P6.9) |
| `scripts/compare-scenes.py <stock_dir> <quasar_dir> [--png d] [--md r.md]` | relatório byte a byte stock × Quasar |
| `scripts/pm4-dump.py`, `scripts/pm4-state-diff.py`, `scripts/mgfx-names.py` | decode de IBs capturados com nomes físicos do mapa MGFX |
| `scripts/make-patch.py <base> <novo> <prefixo>` | gera o patch entre duas árvores Mesa |

No aparelho, `p70-level1-20260927/run-scenes.sh <rótulo> <icd.so|system>`
roda todas as cenas, um processo por cena. Rodar um teste de GPU por vez:
o estado da GPU passa de um processo para o outro.

## Backend Quasar (compute) — cliente NIR e oráculos

Da raiz do repositório:

```powershell
# Unitário host: ownership de NIR emprestado, equivalência e fail-closed
./quasar/scripts/build-nir-client.ps1 -HostOnly -ConstructorTests `
  -OutputDirectory quasar/build-nir-ctor-local-01
./quasar/build-nir-ctor-local-01/sgpu-pipeline-nir-test.exe `
  data/devices/SM-S926B/2026-09-15-nir-constructor-host-01/add-66.spv `
  data/devices/SM-S926B/2026-09-15-nir-constructor-host-01/multiply.spv

# Cliente Android com NIR pertencente ao chamador e rebind de recurso
./quasar/scripts/build-nir-client.ps1 -ResourceRebindClient `
  -OutputDirectory quasar/build-nir-resource-local-01
./quasar/scripts/test-nir-resource-rebind-device.ps1 `
  -Binary quasar/build-nir-resource-local-01/sgpu-nir-resource-rebind-client `
  -Spirv quasar/deps-nir-20260907/fixtures-rebind-01/add1.spv `
  -ReportDirectory data/devices/SM-S926B/local-resource-01 `
  -RemoteDirectory /data/local/tmp/quasar_resource_local_01 `
  -Adb C:/Users/usuario/Downloads/platform-tools/adb.exe
```

Selecione exatamente um de `-ConstructorTests`, `-SessionClient`,
`-RebindClient` ou `-ResourceRebindClient`. `-ConstructorTests` é host-only.
O script lê a versão do Mesa e aplica os shims de API 24/26. Este cliente direto
continua útil como oráculo isolado; a integração RADV é construída pelo overlay
da seção seguinte.

## Baseline RADV 26 Android — somente build

O fork Jim auditado em `b14b8774b8b139a6f11f0948e499ab8cef663d14`
compila o ICD completo para Android/aarch64 com NDK r29. Use uma cópia do
checkout e do glslang 16.6.0 oficial, sempre com diretório novo:

```powershell
./quasar/scripts/build-jim-radv-reference.ps1 `
  -SourceDirectory C:/caminho/jim-radv-xclipse `
  -GlslangDirectory C:/caminho/glslang-16.6.0/bin `
  -OutputDirectory C:/caminho/build-radv-audit-01
```

O script fixa a revisão auditada, configura Mesa 26.2.1/RADV com API 34,
compila `libvulkan_radeon.so`, valida ELF AArch64 e grava
`quasar-radv-build-manifest.json`. O resultado local de 2026-09-19 passou
839/839 e teve SHA-256
`7BD407464F571D6BA272C568A9B4C4A5AEF03CB6722FFD8D9FFC9A9E66EE0F23`.
É **PROVADO SOMENTE NO HOST**: não fazer push nem carregar esse ICD 920 no 940.

Para os modos shadow e install do Quasar, aplique o overlay versionado durante
o build:

```powershell
./quasar/scripts/build-jim-radv-reference.ps1 `
  -SourceDirectory C:/caminho/jim-radv-xclipse `
  -GlslangDirectory C:/caminho/glslang-16.6.0/bin `
  -GlslangArchive C:/caminho/glslang-16.6.0.zip `
  -QuasarSourceDirectory C:/caminho/Quasar/quasar `
  -ApplyQuasarOverlay `
  -OutputDirectory C:/caminho/build-radv-quasar-install-01
```

O script aplica e verifica os patches `0001`, `0002` e `0003`. O build limpo
validado passou 845/845. Após a correção de compatibilidade Mesa 24/26, o ICD
final tem SHA-256
`4B85E807987F965548518B30DCE7EF9D782B1DEEE445A07FF21203F12A17884E`.
Esse hash exato foi carregado no S926B e passou pelo modo
`RADV_QUASAR_INSTALL=1`; `RADV_QUASAR_SHADOW=1` continua disponível para
diagnóstico sem instalação. Um shader não suportado falha fechado, sem fallback
para ACO. O manifesto de build permanece host-only; a promoção GPU está no
[relatório de dispositivo](../data/devices/SM-S926B/2026-09-19-radv-quasar-install-01/RESULTS.md).

Build NIR Android histórico:

```powershell
./quasar/scripts/build-nir-client.ps1 -MesaBuild quasar/deps-nir-20260907/build-android-r29-02 -OutputDirectory quasar/build-nir-android-local-01
```

As seções datadas abaixo são histórico técnico. Status atual: `../PORT_STATUS.md`.

Pipeline restrito: `scripts/build-submit-client.ps1 -Pipeline -OutputDirectory <novo>`.
Build NDK validado: `build-pipeline-20260907-01`; cliente recebe `compact66.spv`,
compila uma vez e testa ownership/reuso e binding inválido.
[Evidências](../data/devices/SM-S926B/2026-09-07-pipeline-01/RESULTS.md).
Para targets Meson de submit/pipeline, também é necessário `sgpu_cp_dir`
apontando ao source Samsung `drivers/gpu/drm/samsung/gpu/sgpu` (soc15d.h).
Meson não foi executado nesta sessão.

Último build testado: `build-shader-reloc-20260907-03`, com opções limitadas
`SGPU_OUTPUT_VA`, `SGPU_DESCRIPTOR_VA` e `SGPU_SYNTH_DESCRIPTOR`.
[Comandos nos JSON, hashes e limites](../data/devices/SM-S926B/2026-09-07-relocation-01/RESULTS.md).

## Shader conhecido — marco posterior de 2026-09-07

`scripts/build-reference.ps1 -OutputDirectory <novo>` gera GLSL/SPIR-V validado,
referência Vulkan Samsung e capturador de ioctls restrito ao próprio processo.
`scripts/build-shader.ps1 -OutputDirectory <novo>` gera submit independente
`sgpu-shader-probe`, usando os snapshots capturados como entradas offline.
Ambos recusam diretórios existentes. O build shader02 passou com e sem dispatch.
[Procedimento, hashes, limitações e comandos](../data/devices/SM-S926B/2026-09-07-shader-01/RESULTS.md).

## API de recursos/submit — marco posterior

`scripts/build-shader.ps1 -OutputDirectory <novo>` agora também compila
`src/sgpu_submit.c` e liga o probe à API `sgpu_submit_run()`. Para testar a
propriedade de reuso no mesmo processo, use:

```powershell
.\scripts\build-submit-client.ps1 -OutputDirectory .\build-submit-client-NOVO
```

O cliente executa `prepare`, dois submits add66 e um controle sem dispatch,
reutilizando o mesmo programa em memória. No S926B, o build
`build-submit-client-20260907-01` passou os quatro retornos, com fence/readback
nos submits e `fd_closed=1` em cada chamada. O protocolo completo, comandos,
VAs, BO list, chunks, estado de contexto, faults e hashes está em
[2026-09-07-submit-api-01](../data/devices/SM-S926B/2026-09-07-submit-api-01/RESULTS.md).
Uma repetição posterior passou um descritor de 64 KiB fornecido pelo chamador,
sem metadata separada; [logs instrumentados](../data/devices/SM-S926B/2026-09-07-descriptor-api-02/RESULTS.md).
O build direto NDK é o caminho validado nesta máquina; Meson foi atualizado,
mas não está instalado neste ambiente.

## Literal completo confirmado

O build `build-shader-literal12345678-20260907-01` aceita a forma observada do
literal `0x12345678`; o build posterior do parser executa também o SPIR-V dessa
constante. O template offline reproduz o BO capturado byte a byte e os submits
comprovados estão em [literal-01](../data/devices/SM-S926B/2026-09-07-literal12345678-01/RESULTS.md),
[literal-03](../data/devices/SM-S926B/2026-09-07-literal12345678-03/RESULTS.md) e
[template-06](../data/devices/SM-S926B/2026-09-07-literal12345678-06/RESULTS.md).
Constantes entre 3 e 63 e outras operações continuam rejeitadas por falta de
captura; isso não é uma afirmação de ISA AMD geral.

Os auditores direcionados atuais e os testes host de ISA/XIR/NIR passaram. A
suíte histórica ampla ainda não está verde: 196 testes produziram 73 falhas e
28 erros neste checkout, principalmente porque auditores antigos esperam
capturas binárias não versionadas ou hashes CRLF enquanto o checkout usa LF.
O inventário completo está no
[relatório atual](../data/devices/SM-S926B/2026-09-19-radv-quasar-install-01/RESULTS.md);
não interpretar essa dívida como aprovação da suíte inteira nem como regressão
do dispatch Vulkan comprovado separadamente.

## CS validado em 2026-09-07

Novo build isolado (recusa diretório existente para preservar experimentos):

```powershell
.\scripts\build-cs.ps1 -OutputDirectory .\build-cs-NOVO
```

Usa o source Samsung reorganizado em `../vendor/SM-S926B-opensource/SM-S926B_16_Opensource/Kernel/kernel`.
O binário `sgpu-cs-probe --prepare` não submete; `--submit [valor-u32]` executa
WRITE_DATA, espera fence por até 2 s e verifica readback/guardas. Use ADB serial
explícito, diretório remoto novo, `timeout 15` e `capture-adb.ps1` com labels novos.
Build `build-cs-20260907-02` passou quatro submits no S926B; **não** usar 01 como
baseline: ele provocou fault por falta de X no IB.
[Logs e contrato exato](../data/devices/SM-S926B/2026-09-07-cs-01/RESULTS.md).

O build antigo abaixo precisa de `-SgpuUapi` apontando para o subdiretório
`include/uapi/drm` desse kernel após a reorganização das pastas.

## Probes anteriores

O build Windows usa NDK r27 (`27.0.12077973`), Clang 18, Android API 34 e AArch64.
O script usa o NDK instalado em `%LOCALAPPDATA%/Android/Sdk/ndk/27.0.12077973`.
Os headers Samsung vêm da pasta irmã `SM-S926B`. Ambos os caminhos podem ser
sobrescritos por `-Ndk` e `-SgpuUapi`. Não é necessário Meson para esse build.

Na pasta `radv-xclipse940`, em PowerShell:

```powershell
.\scripts\build-android.ps1 -Analyze
.\scripts\test-host.ps1 -Python python
```

`-Python` aceita o caminho de qualquer Python 3; os testes usam apenas a biblioteca
padrão. O teste host compila as funções C portáveis de perfil e cálculo de VA como
DLL Windows sem CRT, usando Clang/LLD do NDK, e as executa por ctypes. Seu pequeno
header de errno fica restrito ao build host; Android usa os headers do NDK.

Saídas em `build-android/`:

- `sgpu-memory-probe`: consulta DRM, memória GTT/CPU/VA ou importação PRIME direta.
- `sgpu-import-probe`: importação via libdrm corrigida; não faz VA/CS.
- `sgpu-sync-probe`: contexto e syncobjs/sync_file sinalizados pela CPU; não faz CS.
- `build-manifest.json`: agora registra cinco executáveis quando o sync probe está incluído.
- `xclipse-sgpu-probe`: descoberta de símbolos e diagnóstico do loader.
- `xclipse-profile-test`: teste C do perfil, para executar no Android.
- `build-manifest.json`: hashes dos artefatos, fontes, headers UAPI e versão NDK.

Compilação usa `-Wall -Wextra -Werror`; `-Analyze` também roda o analisador estático
Clang. Os executáveis PIE usam alinhamento de segmentos de 16 KiB. Compilar e
analisar não equivalem a executar ioctls no telefone.

O teste host verifica intervalos/overflow de VA (incluindo 2.000 casos aleatórios
com semente fixa), separação de IDs e correspondência com o JSON Vulkan. A auditoria
ELF verifica o defeito do binário antigo. Nenhum deles testa uma GPU.

## Execução no aparelho

Na validação local de 2026-09-06, `adb devices -l` não listou aparelhos.
Posteriormente o SM-S926B foi conectado e [os testes passaram](../data/devices/SM-S926B/2026-09-06-bringup/RESULTS.md)
como usuário ADB shell, sem root. Use o processo/UID que
tenha acesso ao render node e ao heap. Não é necessário alterar SELinux, bibliotecas
de sistema ou configuração do Eden para estes testes.

```powershell
adb shell mkdir -p /data/local/tmp/radv-bringup
adb push build-android/. /data/local/tmp/radv-bringup/
adb shell chmod 755 /data/local/tmp/radv-bringup/sgpu-memory-probe /data/local/tmp/radv-bringup/sgpu-import-probe /data/local/tmp/radv-bringup/xclipse-profile-test
adb shell /data/local/tmp/radv-bringup/xclipse-profile-test
```

Exemplos em shell do aparelho com permissões adequadas, salvando cada execução:

```sh
cd /data/local/tmp/radv-bringup
timeout 20 ./sgpu-memory-probe > query.txt 2>&1
echo $?
timeout 20 ./sgpu-memory-probe --memory > native-memory.txt 2>&1
echo $?
timeout 20 ./sgpu-memory-probe --heap /dev/dma_heap/system-uncached > prime-import.txt 2>&1
echo $?
timeout 20 ./sgpu-import-probe --heap /dev/dma_heap/system-uncached > vendor-import.txt 2>&1
echo $?
timeout 20 ./sgpu-import-probe --size 4096 > vendor-import-4k.txt 2>&1
echo $?
timeout 20 ./sgpu-memory-probe --heap /dev/dma_heap/system-uncached --map-import > imported-va.txt 2>&1
echo $?
timeout 20 ./sgpu-sync-probe > context-sync-file.txt 2>&1
echo $?
```

Os probes não contêm timeout interno; o wrapper limita o processo, mas não garante
interromper uma syscall presa no kernel. Nenhum teste submete comandos GPU.

Se `dlopen` falhar por namespace, o teste PRIME direto continua disponível. Não
interprete essa falha como rejeição do DMA-BUF pelo SGPU. Para comparar resultados,
guarde o hash da biblioteca efetivamente carregada, versão de kernel e os logs.

| Resultado | Interpretação |
| --- | --- |
| Memória nativa passa | Alocação/CPU/map/unmap passaram no novo probe; GPU não testada |
| PRIME direto falha | O log identifica request e errno para investigar kernel/exporter |
| PRIME passa, vendor falha | Investigar namespace/ABI/libdrm e etapas posteriores, inclusive lseek |
| Vendor passa | Importação corrigida demonstrada; ainda falta VA/CS/fence/compute |

## Frontend NIR experimental (2026-09-08)

O frontend antigo continua independente. `scripts/build-mesa-nir.ps1` compila
Mesa 24.3.4 sem drivers; `scripts/build-nir-client.ps1` linka o frontend/lowering
novo ao emitter/API existentes. Há builds Windows compile-only e Android com
submit opt-in. Use diretórios novos. Dependências, hashes, comandos exatos e
resultados no S926B estão no [relatório NIR](../data/devices/SM-S926B/2026-09-08-nir-gpu-01/RESULTS.md).

## ASTC experimental, validação host

Para o candidato [perf6-r1](../packages/quasar940-adrenotools/perf6-r1/README.md),
aplicar 0033–0038 após a base ASTC, na ordem versionada. Replay:
`python quasar/scripts/verify-mesa-series.py <mesa> <output.json> --through 38`.
Mesmo alvo Android; `build-astc-package.ps1 -DriverSo <so> -Replay <json>
-Output <new-dir> -Variant perf6-r1` exige replay 38 e gera identidade distinta.
`build-adpf-lifecycle-test.ps1 -MesaSource <mesa> -Output <new-dir>` gera teste
sem GPU/serviço real. [Resultados e limites](../data/devices/SM-S926B/2026-10-06-perf6-audit-34/RESULTS.md).

O [0032](radv-integration/mesa-26.3-devel/bcn-astc-20261005/README.md) é aplicado
depois de 0031 e acrescenta `BC_OUT_ASTC` ao build de shaders. Compile o mesmo
alvo `src/amd/vulkan/libvulkan_radeon.so`, sem o addon perf1. O replay estendido:
`python quasar/scripts/verify-mesa-series.py <mesa-source> <output.json> --through 32`.

`test-astc-pack.py --source <mesa> --zig <zig.exe> --astcenc <astcenc.exe> --output <build-dir>`
compila o packer exato e usa Arm 5.7.0 como decoder independente; registra perda
de qualidade separadamente. `test-astc-policy.py` aceita `--source`, `--zig`,
`--output` e executa as funções reais de formato/swizzle. [Resultados](../data/devices/SM-S926B/2026-10-05-astc-port-31/RESULTS.md).

`build-astc-probe.ps1 -MesaSource <mesa> -Output <new-dir>` compila o controle
nativo para API34; não executa GPU nem configura launcher. `build-astc-package.ps1`
recebe `-DriverSo`, `-Replay`, `-Output`, recusa saída existente e gera ZIP
com licença. Não interpretar compilação como validação do 940.

## Meson genérico em Linux/Android

O build básico de descoberta e perfil permanece disponível:

```sh
meson setup build
meson compile -C build
meson test -C build
```

Para habilitar os probes com UAPI Samsung, configure
`-Dsgpu_uapi_dir=/caminho/para/kernel/include/uapi/drm` e, em cross-build, forneça
o cross-file do seu NDK. Não aponte para o `amdgpu_drm.h` desktop. O fluxo Meson
não foi executado nesta máquina; o build Android direto foi compilado e analisado.
