# diag1 — primeira falha de submit/sync, não um fix de gameplay

**Atualização posterior:** Cuphead com diag1 no Ludashi TESTED / FAIL,
first fault sync.materialize ETIME ~5,08 s. RGBA8 nativo diag1 PASS; GTA
diag1 segue NOT TESTED. Série vigente 0019 e [diag2](../gta-diag2-20261001/README.md)
enviado ao telefone; cache externo termina em diag2, não neste addon.
[Evidência nova e limites](../../../../data/devices/SM-S926B/2026-10-01-cuphead-pool-06/RESULTS.md).
O restante registra a entrega histórica do diag1 sobre 0018.

Addon de diagnóstico sobre Mesa `26.3.0-devel`
`e1f3f372c4a661cd0e71a0cdafc4d469d56ecf35` + **0001–0018**.
Não é o patch 0019 e **não entra na série de produção**.
O teste GTA SA com 0018, `descriptorBuffer=0` e `opaque` também falhou.
Agora o próximo passo é capturar a primeira falha instrumentada, mantendo
essa configuração, em vez de repetir esses controles.

## O que muda

- Ring em RAM com os últimos 256 eventos: sequência, relógio monotônico,
  thread, queue/family/index, handles/points de sync e início/fim das chamadas.
- Submit DRM: contexto, BO-list handle, até quatro IBs (IP/ring/VA/tamanho),
  retorno bruto, `errno` capturado imediatamente e duração.
- Sync: import/export/transfer, materialização e waits. O timeout de 5 s
  preexistente de materialização fica inalterado. `ETIME` de waits ordinários
  não dispara dump; pode ser um polling normal, não device loss.
- Perda de queue/device: arquivo/linha/motivo; resultado de `radv.submit`
  antes de ser convertido em `VK_ERROR_DEVICE_LOST`.
- No erro de CS submit: consulta somente leitura do reset do contexto;
  resultado e flags registrados, inclusive erro se a consulta não funcionar.
- Primeira falha: dump do ring; até oito marcadores de falha por processo.
  Saída em stderr **e** Android logcat, tag `QUASAR_DIAG`, nível ERROR.

Ligado por padrão **apenas neste addon**; `QUASAR_DIAG=0` o desliga.
`READY version=diag1 baseline=0018` confirma inicialização do logger.
As funções do logger preservam `errno`. Não mudamos features, shaders,
encodings, cache policy, PM4, workarounds, timeout ou regra de sucesso/erro.
Há custo de CPU/lock e de saída no dump; não usar esta build para medir FPS.

O primeiro erro observado pode ser consequência de um fault anterior.
`errno` em marcadores Vulkan de alto nível pode ser residual; o retorno
bruto/errno/duração junto ao ioctl/wait é a referência de baixo nível.
Endereço de IB **não** é automaticamente o endereço do recurso que falhou.
Não prometemos VM-fault/shader culpado sem evidência do kernel. Se houver
hang sem nenhuma chamada instrumentada retornar erro, este ring não será
despejado automaticamente. Se o processo morrer abruptamente, o histórico
em RAM pode se perder. Não há watchdog, probe GPU ou recovery adicional.

## Aplicação e verificação

Sobre uma árvore que já corresponda exatamente à série 0001–0018:

```sh
git apply --check <series>/gta-diag1-20261001/diagnostic-trace.patch
git apply <series>/gta-diag1-20261001/diagnostic-trace.patch
python <Quasar>/quasar/scripts/verify-diag-addon.py <mesa-source> <fresh-manifest.json>
ninja -C <mesa-build> src/amd/vulkan/libvulkan_radeon.so
```

Replay: **18 patches de produção + 1 addon, 105 arquivos PASS**.
O verificador normal `verify-mesa-series.py` é para produção, sem addon.
Não misturar o binário diagnóstico com o ZIP de produção. A árvore externa
usada nesta máquina permanece com o addon e o build correspondente.
Ao voltar à produção, primeiro verificar a árvore diagnóstica; remover
somente este addon com seu patch reverso, conferir a série de produção e
recompilar em output separado. Não usar reset/checkout destrutivo.

NDK r29/API 34, ARM64, configuração Mesa anterior preservada. O build
incremental terminou sem warnings de C/link. A regeneração Meson emitiu
avisos de ambiente Windows/cross já conhecidos; não é um build completo
"zero warnings". Mako 1.4.3/PyYAML 6.0.3/MarkupSafe 3.0.3 foram instalados
somente no output ignorado `quasar/build-gta-diag1-20261001/python-deps`.
Detalhes e hashes no [relatório](../../../../data/devices/SM-S926B/2026-10-01-gta-diag1-04/RESULTS.md).

## Uso / coleta

**Ludashi posterior:** Cuphead/GTA com 0018 também falharam; diag1 ainda não
testado. Manter baseline desse app (auto/BCn=3, Proton 11, DXVK 2.3.x), só
trocar ICD. Coletar com `collect-gta-diag.ps1 -Package com.ludashi.benchmark`.
Não forçar opaque/off do GameNative nesta nova reprodução.
[Imagens e configuração real](../../../../data/devices/SM-S926B/2026-10-01-winlator-games-05/RESULTS.md).
As instruções seguintes de opaque/off são **para GameNative**.

Importar `Downloads/AMD_RADV_Quasar_v0.1.8-diag1.zip` e selecionar
**Quasar-v0.1.8-diag1** no GameNative. Manter `opaque` e `DXVK_CONFIG`
com valor `dxvk.enableDescriptorBuffer = False`; não adicionar outra variável
para ativar o diagnóstico. Após a tela parar, manter o processo aberto:

```powershell
# Na raiz do Quasar, com o telefone disponível no ADB
./quasar/scripts/collect-gta-diag.ps1
```

O coletor não reinicia apps, não limpa logcat e não submete trabalho à GPU.
Captura logcat do UID GameNative e tenta copiar o Wine debug público. Logs
completos ficam no output ignorado `quasar/build-gta-diag-capture-<label>`;
podem conter ENV/dados pessoais, portanto não devem ir para o Git.
`diagnostic-summary.json` contém só os marcadores e uma whitelist mínima
de identificação/configuração. Não interpreta automaticamente a causa.

Resultados do resumo:

- `FAULT_CAPTURED`: falha instrumentada; olhar `FAULT number=1` e histórico.
- `READY_ONLY`: logger iniciado, mas nenhuma falha instrumentada capturada.
- `TRACE_INCOMPLETE`: só histórico parcial; o começo da captura pode faltar.
- `NO_DIAG_MARKERS`: verificar pacote selecionado, processo e retenção do log.

## Escopo validado

Compilação/link, ZIP/ELF, replay, sintaxe PowerShell e seis testes do parser:
**PASS**. `test_diag_logger.c` compilado com `-Wall -Wextra -Werror` para
Android ARM64 e executado no S926B: **PASS CPU**, ligado/desligado exit 0,
256 eventos ordenados, oito falhas sintéticas, errno preservado e marcadores
stderr/logcat idênticos. ADB voltou após a interrupção. Coletor executado PASS;
execução do ICD diagnóstico/GTA: **NOT TESTED**.
Não atribuir à build diagnóstica a regressão GPU já medida do 0018 puro.

Selftest CPU reproduzível (não inicializa Vulkan nem submete GPU):

```sh
# Compilar no host com NDK, includes da árvore diagnóstica e -llog -pthread
aarch64-linux-android34-clang -std=gnu11 -O2 -Wall -Wextra -Werror \
  -I<mesa-source>/src <Quasar>/quasar/tests/test_diag_logger.c \
  <mesa-source>/src/util/quasar_diag.c -llog -pthread -o <fresh-output>/test-diag-logger
# Copiar para diretório novo de /data/local/tmp; executar no Android
./test-diag-logger
QUASAR_DIAG=0 ./test-diag-logger disabled
```

Esperado: ambos exit 0, `gpu_tested=0`, errno preservado; ligado gera
256 eventos ordenados e oito falhas sintéticas; desligado não gera marcadores.
Essas falhas sintéticas validam o logger, **não** são faults do GTA/GPU.
Conferir os dois logs e logcat do PID do teste:

```sh
python <Quasar>/quasar/scripts/verify-diag-logger.py logger-on.log logger-off.log logger-logcat.log <fresh-output.json>
```
