# Cuphead — corrupção restante e captura de upload (2026-10-06)

## Estado

**Perfil vigente: perf-restored, pedido posterior em 06/10.** Desempenho
recolocado, BCn/ASTC 0030–0032 e addons fora. Usuário relatou solução; título
limpo em screenshot e pacote em maps confirmados. Detalhes no fim.

**Addons retirados; rollback entregue em 06/10.** Por solicitação
do usuário, perfil ativo voltou à fonte geom7 0001–0029, sem 0030–0039 nem
addons. O usuário relata **TESTED / FAIL visual**, retornando ao aspecto
de antes da identificação. Não há nova captura confirmando maps/driver;
este registro é relato do usuário, não medição nativa ou diagnóstico causal.

**OPEN:** causa restante do glitch. O perf6-r2 foi testado em duas aberturas
e ainda falha visualmente, mesmo com BC3 nativo no log.
[Resultado anterior e screenshots](../2026-10-06-cuphead-name-35/RESULTS.md).
Os controles e candidatos abaixo são histórico, não a build ativa.

## Dimensões reais, controles nativos

Usuário encerrou Cuphead; ausência do processo verificada antes dos submits.
Mesmo loader/Wrapper/camada instalada, AUTO=1, BCn=3, ID Samsung forçado,
cache desligado e ADPF=0. Nenhuma lib global substituída. `img` voltou ao
valor vazio após a captura de formatos do jogo.

- BC3_UNORM **1024×512**, upload core: perf6-r2 **byte-exato Samsung**,
  `wrong=0`, guards zero, contadores SGPU estáveis.
- A8_UNORM_KHR, upload core: **60/60 checks PASS**, cinco dimensões até
  **2048×2048**, transferência, sample, render, clear, blit e blend; guards
  zero e contadores estáveis. Não é comparação A8 com stock (stock não
  anuncia maintenance5), nem prova do shader real do jogo.
- R8 de controle inicialmente encontrou uma divergência de 1 LSB no
  clear parcial com 0,3: Samsung e Quasar deram **o mesmo resultado**.
  Corrigido o gabarito para usar 0,25 e evitar a fronteira de arredondamento;
  reexecutado: **60/60 PASS Samsung e 60/60 PASS Quasar**. Não era o padrão
  de corrupção do jogo.

A8 e R8 também reexecutados com upload por fila compute dedicada e passagem
de ownership exclusiva para graphics, com semáforo binário e espera finita.
**A8 Quasar 60/60, R8 Quasar 60/60, R8 Samsung 60/60 PASS**. Não altera o
caminho padrão do harness: segunda fila é opt-in `BCN_UPLOAD_QUEUE=compute`.

**SUPPORTED:** BC3/A8 básicos nas dimensões observadas funcionam.
**OPEN:** uploads reais, filas e estado usados pelo jogo. Não generalizar
esses controles para descartar toda sincronização/layout/shader.

## Addon cuphead-upload1

[Fonte e contrato](../../../../quasar/radv-integration/mesa-26.3-devel/cuphead-upload-20261006/README.md).
Produção 0001–0039 + um addon, replay **39+1 / 114 arquivos PASS** e build
Android PASS. Snapshot da origem CPU durante a gravação de cópia, até
quatro BC3_UNORM 1024×512 por processo, bounds verificados. Não muda bytes
do upload nem comandos GPU. Se o jogo escrever depois da gravação, a
captura não representa necessariamente os bytes no momento do submit.

Sonda com dados conhecidos, `capture-validated`, PID 2804:

- 524.288 bytes na origem e no arquivo capturado, **cmp idêntico**;
- SHA256 de ambos: `fadcae94c7fec38a0312c8c5b4d53f91a3b16606063fe0fd301754474b73499f`;
- readback BC3 byte-exato Samsung, `wrong=0`, guards zero;
- contadores SGPU antes/depois idênticos.

Isso prova a fidelidade do recorder para o buffer conhecido. Não prova o
conteúdo real do jogo nem elimina a limitação temporal acima.

## Entrega e próximo critério

[Pacote](../../../../packages/quasar940-adrenotools/cuphead-upload1/README.md),
três entradas (meta, ICD, LICENSE), sem camada externa. Downloads PC e
telefone, hash verificado:

- ZIP 4.425.355 bytes, SHA256 `bddc2c965d79202eb9c4f602de027d3f3b6de27f62a8d056fbae20a69eb7bec1`;
- SO 18.357.936 bytes, SHA256 `fccf35bb92444d91342ae6ac354ffd8e88229701ea3cadfeb8d383be45788c70`.

## Captura real e replay

Cuphead PID 5058, driver upload1 confirmado em maps, DXVK 2.7.1-1-gplasync.
[Tela](capture/upload1.png) ainda FAIL visual. Quatro arquivos completos de
524.288 bytes, todos diferentes, salvos no PC; conteúdo decodificado limpo
do efeito de filme, sem as listras da tela. Assets/blocos/previews permanecem
privados no diretório ignorado. [Trecho do log](raw/cuphead-upload-excerpt.log).

DXVK usa graphics (0,0) e transfer (1,0); `qf=1` na captura é a enumeração
RADV **COMPUTE**, não SDMA. O teste escolhe família compute sem graphics,
não assume que o índice Vulkan coincide com a enumeração interna do RADV.

| Origem capturada | Offset de upload | Replay r2 graphics | Replay r2 compute + offset real |
| --- | --- | --- | --- |
| bc3-1 | 1.572.864 | byte-exato Samsung | byte-exato Samsung |
| bc3-2 | 2.097.152 | byte-exato Samsung | byte-exato Samsung |
| bc3-3 | 2.621.440 | byte-exato Samsung | byte-exato Samsung |
| bc3-4 | 3.145.728 | byte-exato Samsung | byte-exato Samsung |

Quatro controles Samsung/core, quatro r2/core e quatro r2/compute no offset
real: `wrong=0 exact_diff=0` contra stock, guards zero, seis contadores
estáveis. Controle adicional da primeira captura/compute com offset zero
também exato. O gabarito CPU do stock difere até 2 LSB; o oracle comparativo
do r2 exige **zero** diferença. `BCN_UPLOAD_OFFSET` é limitado a 16 MiB,
alinhado ao bloco, somente na variante cuphead; nenhum formato antigo mudou.

**SUPPORTED:** os quatro bitstreams e suas cópias básicas são corretos.
**OPEN:** flags/views, descriptors ligados no draw, filas/estado do jogo e
texturas não capturadas. Os snapshots durante recording não substituem
readback da imagem consumida pelo draw.

## Cache e passes de shader históricos

A/B mesmo upload1, apenas propriedade `debug.mesa.radv.debug=nocache`,
sem apagar caches: [tela](capture/upload1-nocache.png) continua FAIL.
Propriedade restaurada a vazio. **SUPPORTED contra cache RADV como explicação
suficiente**, não refutação de todo cache do Wrapper/DXVK. O log atual
também mostra `descriptorBuffer=0`; não atribuir esse caso a heap descriptor
buffer sem outra evidência.

Recompilado `vk-cuphead-pass-probe` com os três pares SPIR-V privados
capturados em 03/10 (não shaders capturados novamente em 06/10): em 1280×720,
identity/transpose/repeat/negative/captured-transform/filtros vertical e
horizontal **7/7 PASS r2 e 7/7 PASS Samsung**, guards zero, contadores estáveis.
Esses controles usam RGBA8 gerado e constantes do harness. Não provam os
draws da sessão atual nem eliminam uma falha específica de imagem BC3/view.

[Logs e contadores](raw/native-logs.tar.gz): 25 execuções, 75 arquivos,
**somente probe.log/gpu-before/gpu-after**, nenhum shader/readback/asset.
Fonte/manifest das sondas: [upload](upload-probe-build.json),
[offset](offset-probe-build.json), [A8](a8-build.json),
[A8 async](a8-async-build.json), [BC3 async](bcn-async-build.json).
[36 contratos host PASS](raw/focused-tests.log) não são CTS nem PASS do jogo.

## Continuação: upload2

[upload2](../../../../packages/quasar940-adrenotools/cuphead-upload2/README.md)
acrescenta metadados de imagem/view ao recorder, preservando o upload1.
Addon separado, não 0040: replay **39+1 / 114 arquivos PASS**
([registro](replay-upload2.json)), build Android 4/4 PASS.
Sonda conhecida por compute: 524.288 bytes capturados exatos (mesmo SHA acima),
pixels byte-exatos Samsung, guards/counters estáveis. Descriptors apenas
registrados, nunca alterados. Máximo 160 views BC3 1024×512 por processo.

Entregue ao PC/telefone com hash conferido:

- ZIP 4.426.191 bytes, SHA256 `a89acec4c4796ac6d01777794f0093d78fed93ddf09f2146adc781388945c5e3`;
- SO 18.358.560 bytes, SHA256 `932749ec082aef471c3d02f604b41f622dc16de4c267d0f5af34b3db6b3fc099`.

Cuphead PID 10427, upload2 confirmado em maps: **TESTED / FAIL visual**,
[tela](capture/upload2.png). Usuário relatou **piora**; o addon não é promovido
como fix, e essa observação não isola causalidade de uma mudança GPU.
[Metadados](raw/upload2-excerpt.log): flags=8 (MUTABLE_FORMAT), usage=7,
uma camada/mip, sharing exclusivo, swmode=26, swizzles 64/192/32/160.
Views BC3_UNORM, 2D, range zero/uma camada e mip, componentes identity.
Não confundir a tela da configuração do launcher com a captura do jogo.

Reproduzidos separadamente padding (swizzles 128/64), MUTABLE_FORMAT,
usage=7 e a primeira captura real/offset 1.572.864 pela fila compute:
**seis execuções byte-exatas Samsung**, guards e contadores estáveis.
A sexta copia quatro imagens num staging buffer/CB: primeira real,
três seguintes com padrões distintos, swizzles 64/192/32/160 como no jogo.
**Só a primeira imagem tem readback verificado**; não é PASS de quatro
texturas nem prova de todos os batches do DXVK.
[Manifest do batch](batch-build.json).

## Draw1 — comparação com o recurso ligado ao draw

[Addon completo](../../../../quasar/radv-integration/mesa-26.3-devel/cuphead-upload-20261006/README.md)
substitui upload2 sobre produção 39. Replay **39+1 / 116 arquivos PASS**
([registro](replay-draw1.json)), build Android PASS. Sem omissão de draws,
escrita de descriptors, mudança PM4 ou waits de submit. Retém debug SPIR-V
e registra o primeiro estado de até 96 pares PS/VS; buffers/views são
rastreadores limitados com remoção na destruição, não captura de todos os
estados dinâmicos. Readback bruto de até quatro BC3 1024×512: só BO real,
até 64 MiB, bounds de binding e tamanho validados, teste de idle com timeout
zero, mmap PROT_READ temporário. Limite total de blobs 32 MiB.

Validação conhecida, jogo fechado:

- `draw1-known`: BC3 PASS, shader do cliente SPIR-V e descriptor/image ligados;
- `draw1-raw-validated`: pixels PASS, dump opt-in recusado com exit=2 porque
  a primeira verificação exigia coerência de **todos** os tipos compatíveis,
  mesmo os não escolhidos. Sem falha GPU. Corrigida a sonda para **alocar**
  memória HOST_VISIBLE|HOST_COHERENT somente nesse opt-in;
- `draw1-raw2-validated`: os 524.288 bytes do recorder e da imagem completa
  mapeada pela sonda são **idênticos**, SHA256
  `de7d0394b8d8eb72735f43ec473c91fdbe82023faa90ef18cf7145b82b8272ae`;
- `draw1-pass-state`: sete passes históricos PASS; snapshots UBO incluem
  matrizes identity e pesos conhecidos do harness. Shaders meta sem SPIR-V
  são registrados como indisponíveis, não dados zero;
- contadores SGPU e guards estáveis em todos esses controles.

[Logs adicionais](raw/state-draw-logs.tar.gz): dez execuções / trinta arquivos,
somente probe.log e contadores; nenhum asset, shader binário ou readback.
[Build da validação](draw-validation-build.json).

[Pacote draw1](../../../../packages/quasar940-adrenotools/cuphead-draw1/README.md)
enviado ao PC/telefone, hash conferido; [manifest](manifest-draw1.json).
**Execução no Cuphead não confirmada e continuação cancelada pelo usuário**.
Uma abertura posterior carregou upload2, não draw1; não atribuir resultado
ao pacote ainda não carregado. Draw1 foi retirado da fonte ativa.

Esses snapshots são durante recording, antes do submit. Idle do BO não
garante o conteúdo consumido por um draw futuro nem exclui escrita posterior.
Critério ainda não cumprido: correlacionar shader/constantes/imagem realmente
ligados no Cuphead antes de uma correção. Dados integrais continuam privados.

## Rollback29 — retirada dos experimentos recentes

O pedido inclui ASTC/BCn e mudanças de desempenho, GPU, memória, compilador,
CPU/FEX. Aplicados inversamente os addons e patches 0030–0039 na fonte
externa; **FEX/Wine/configurações do contêiner não foram alterados**.
Histórico Git/evidência preservados, sem reset ou force-push.
[Replay da fonte](replay-rollback29.json): **29 patches / 109 arquivos PASS**,
base exata `e1f3f372c4a661cd0e71a0cdafc4d469d56ecf35`.

Build Android final 141/141 PASS. A primeira tentativa referenciava um objeto
ADPF removido em dois archives thin antigos; os archives gerados foram
movidos para backup e reconstruídos. Isso não foi falha de execução GPU.
[Manifest de empacotamento](manifest-rollback29.json) e
[pacote entregue](../../../../packages/quasar940-adrenotools/rollback29/README.md).
Hash PC/telefone conferido. Não foram executadas sondas GPU desta rebuild.

**Retirada também a identificação por nome 0039**: a base mantém o
0024/driverID Samsung, mas retorna ao nome `Quasar MAGELLAN`. A camada
instalada capturada em 06/10 rejeita esse nome; a falha BC3/core é PROVEN
no A/B anterior. Isso não explica automaticamente todo o glitch do jogo:
com nome corrigido no r2 ele também falhava. BC4–BC7 voltam aos limites
anteriores ao 0030, com a emulação antiga desativada por padrão.

Após entrega, usuário: “não arrumou […] voltou ao estado […] antes do
driver id”. **Cuphead TESTED / FAIL visual por relato; causa restante OPEN**.
Não declarar remoção do 0024 no código, nem FPS melhor, nem rollback eficaz.

## Perf-restored — desempenho restaurado, Cuphead visual correto

O usuário solicitou explicitamente recolocar desempenho e depois documentar,
retirar o que quebra e fazer push. Perfil final: **0001–0029 + 0033–0039**,
sem BCn/ASTC 0030–0032 ou addons upload/draw. Patches 0033–0038 aplicados
diretamente sobre rollback29; 0039 restaurado como identificação verdadeira
Xclipse 940, não transcode. 0024/driverID preservado. Sem alteração de
FEX/Wine/configurações do contêiner, sem nova opção arriscada ativada.

[Replay perf-restored](replay-perf-restored.json): **36 patches / 113 arquivos PASS**.
Build Android **163/163 PASS**. [Manifest](manifest-perf-restored.json),
[pacote](../../../../packages/quasar940-adrenotools/perf-restored/README.md).
ZIP entregue PC/celular, hash conferido. Rebuild não reaplicou 0030–0032.

**TESTED / PASS visual no escopo observado:** usuário informou “ARRUMOUUU”,
depois “Gameplay também está correto”. Cuphead PID 22380, `/proc/22380/maps`
confirma `Quasar 940 v0.2.5 performance restored/vulkan.quasar.so` e Wrapper.
Capturas ADB sem listras/camada oliva: [título](capture/perf-restored-title.png)
e [tutorial/gameplay](capture/perf-restored-gameplay.png), com personagem,
cenário e HUD visíveis. Sem readback/oracle pixel-a-pixel dessa execução.
Loading/transições/partículas/todas as fases não foram individualmente
capturados ou validados; não é certificação de todo o jogo.

**Causalidade:** a combinação final funciona e preserva desempenho/identidade.
Isso sustenta retirar 0030–0032 da build ativa, mas não isola qual patch,
shader ou ramo causava a falha. Não afirmar BC6H/ASTC como culpado específico
nem correção da causa raiz. Esses patches ficam preservados como histórico
desativado para investigação futura, não recomendação de reativação.

O log registra ADPF indisponível por erro de carregamento de libandroid
(`OpenSSL_add_all_algorithms` ausente em libsqlite), sem serviço de hints real.
Não atribuir o visual correto nem FPS ao ADPF. Números do HUD nas capturas
não são benchmark pareado. Nenhuma sonda GPU executada com o jogo aberto.
Logs/maps integrais ficam privados; somente screenshots/evidência focada
e manifests são públicos. O manifest `gpu_tested=false` descreve o
empacotamento anterior ao teste, não nega esta validação posterior do jogo.

Fechamento host: [44 contratos de perfil/patches PASS](raw/final-profile-tests.log)
e [55 testes fundamentais host PASS](raw/final-fundamental-host-tests.log).
Esses testes não são regressão GPU/CTS. [Aviso ADPF capturado](raw/perf-restored-adpf.log).
[Auditoria de navegação](navigation-final.json): nenhum link local quebrado.
