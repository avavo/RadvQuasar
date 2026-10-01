# GTA SA / GameNative — A/B Samsung × Quasar com DXVK info

**Nota posterior:** [0018 / import FD 32-bit](../2026-10-01-gta-import-va32-03/RESULTS.md)
corrige um bug nativo comprovado. GTA foi retestado com 0018 e falhou com
descriptor buffers ativos e efetivamente desligados. Off sozinho não resolve.
O texto abaixo preserva o diagnóstico/estado da rodada 0017, anterior ao fix.

2026-10-01, America/Sao_Paulo (UTC−03). **Quasar 0017/r2: TESTED / FAIL.**
Dois lançamentos separados registraram `VK_ERROR_DEVICE_LOST` na apresentação,
submissão e espera de fence. O controle Samsung foi agora capturado: frames
continuam após um reset D3D9, sem device loss na janela observada.
**Causa primária OPEN; nenhum fix, build ou alteração de configuração nesta rodada.**

Esta rodada complementa o [diagnóstico com DXVK desligado](../2026-10-01-gta-sa-gamenative-01/RESULTS.md).
O usuário alternou os drivers e informou que manteve o restante do contêiner
igual. Não foi um replay automatizado com entradas/cena/duração idênticas;
o controle curto não prova estabilidade indefinida do Samsung.

## Configuração e identidade observadas

- SM-S926B / Xclipse 940, Android 16, ADB como `uid=2000(shell)`, sem root.
- GameNative 1.2.1, Bionic, `wrapper-gamenative`, FEX 2605 / EXTREME.
- Wine `proton-10.0-arm64ec-2`; executável GTA SA x86.
- DXVK **`v2.7.1-1-gplasync`**, build x86 clang 22.1.8; seleção
  `2.7.1-1-gplasync-0`, async=1, asyncCache=1. `DXVK_LOG_LEVEL=info` confirmado.
- `WRAPPER_RESOURCE_TYPE=auto`, `WRAPPER_DISABLE_PRESENT_WAIT=0`,
  `WRAPPER_EMULATE_BCN=3`, `WRAPPER_BCN_GPU=1`; `DXVK_CONFIG` vazio no lançamento.
- Reset D3D9 pede 800×600, `A2R10G10B10`, auto-depth `D24S8`, fullscreen.
  São parâmetros D3D solicitados, não prova de formatos Vulkan nativos usados.
- Quasar: ID `Quasar-v0.1.7-0017-r2`,
  `Wrapper(Quasar MAGELLAN Mesa 26.3.0-devel)`, Wrapper driver 26.2.99;
  aviso de recusa de `system-uncached` do 0017 observado.
- Samsung: ID `System`, `Wrapper(Samsung Xclipse 940)`, Wrapper driver 24.0.534.

As versões acima são as identidades que o DXVK recebeu pelo Wrapper; não são
uma medição da versão de código do Wrapper nem um hash do ICD privado instalado.
O [ZIP r2 no PC](../../../../packages/quasar940-adrenotools/README.md) permanece
com o SO 0017 validado, sem reempacotamento ou recompilação nesta rodada.

## Linha do tempo — duas falhas e o controle intermediário

| Horário local | Evento |
| --- | --- |
| 18:49:21.952 | Quasar A: lançamento com Proton |
| 18:49:29.131 | DXVK identifica Wrapper/Quasar; `descriptorBuffer=1` |
| 18:49:34.262 | XServer `BadImplementation`, opcode −103, durante criação do swapchain; frames continuam depois |
| 18:51:52.888 | Quasar A: `Device reset` / `D3D9DeviceEx::ResetSwapChain` |
| 18:51:58.569 | Frame-hook 45,4 fps, GPU busy 100% |
| 18:52:02.976–.980 | `VK_ERROR_DEVICE_LOST`: Presenter, command submission e WSI fence |
| 18:52:03.641 em diante | Frame-hook zero; não tratar overlay anterior como FPS atual |
| 18:52:23.122 | Guest termina com status 137; o log não determina se foi encerramento pelo usuário ou morte espontânea |
| 18:52:38.245 | Samsung: DXVK identifica Wrapper/Samsung; `descriptorBuffer=0` |
| 18:52:38.694 | Samsung também registra `BadImplementation`, opcode −103 |
| 18:52:43.131–18:53:18.624 | Samsung apresenta frames; counters iniciais não são prova de 60 fps em todo gameplay |
| 18:53:19.270 | Samsung: reset D3D9 com os mesmos parâmetros solicitados |
| 18:53:28.726–18:53:53.998 | Samsung: samples 29,7–40,8 fps; continua apresentando, sem `VK_ERROR_DEVICE_LOST` nessa janela |
| 18:53:57.335 | Guest Samsung termina com status 137; mesma ressalva acima |
| 18:54:12.409 | Quasar B: novo DXVK/Wrapper/Quasar, `descriptorBuffer=1` |
| 18:54:17.522 | `BadImplementation` durante criação do swapchain; há frames depois |
| 18:54:45.484 | Quasar B: novo reset D3D9 |
| 18:54:53.093 | Frame-hook zero, GPU busy 100% |
| 18:54:56.029–.033 | Segundo `VK_ERROR_DEVICE_LOST`, incluindo submissão e WSI fence |
| 18:56–18:58:37 | Quasar B: samples continuam zero; em 18:58:38 o GTA ainda existe, sleeping, 74 threads |

Reset D3D9 → primeiro erro Vulkan: **10,088 s** no Quasar A e **10,545 s**
no B. Isso é correlação temporal, **não timeout do kernel demonstrado**.
`Device reset` no log de DXVK é reset da API D3D9, não evidência de reset SGPU.
O usuário relatou recuperação temporária da imagem e nova parada; não há
evidência de recuperação do mesmo `VkDevice` depois de ficar lost.

Trechos sanitizados:

```text
18:52:02.976 Presenter: Got VK_ERROR_DEVICE_LOST, recreating swapchain
18:52:02.978 DxvkSubmissionQueue: Command submission failed: VK_ERROR_DEVICE_LOST
18:52:02.980 Presenter: Failed to wait for WSI fence: VK_ERROR_DEVICE_LOST
18:52:38.245 Found device: Wrapper(Samsung Xclipse 940) (Wrapper driver 24.0.534)
18:52:38.273 descriptorBuffer : 0
18:52:38.694 handleNormalRequest: XRequestError for opcode=-103: com.winlator.xserver.errors.BadImplementation
18:53:28.726 PowerMetrics: fps=34,4 gpu=30%
18:54:12.409 Found device: Wrapper(Quasar MAGELLAN Mesa 26.3.0-devel) (Wrapper driver 26.2.99)
18:54:12.436 descriptorBuffer : 1
18:54:56.030 DxvkSubmissionQueue: Command submission failed: VK_ERROR_DEVICE_LOST
```

## Correção da hipótese XServer / Present

**PROVEN no log: o mesmo erro existe no Samsung sem parar os frames.**
Também aparece no Quasar antes de renderizar normalmente. Logo o
`BadImplementation` isolado não discrimina os drivers nem demonstra a causa
do congelamento. A associação do primeiro relatório fica rebaixada a pista
não específica; não justifica um fix no XServer.

O log de DXVK confirma device loss no caminho Quasar/Wrapper, mas não revela
qual camada originou o erro nem qual comando/shader/recurso foi responsável.
A [especificação Vulkan](https://docs.vulkan.org/spec/latest/chapters/devsandqueues.html#devsandqueues-lost-device)
distingue dispositivo lógico perdido de perda do dispositivo físico.
GPU busy 0/100%, áudio vivo e `VK_ERROR_DEVICE_LOST` não demonstram, sozinhos,
falha física da GPU. O controle Samsung iniciou depois da primeira perda,
sem reboot efetuado por nós.

## Features do DXVK: diferença de caminho, não causa provada

| Feature/caminho observado | Quasar | Samsung |
| --- | --- | --- |
| `descriptorBuffer` | 1; sampler heap 32 KiB, resource heap 4096 KiB | 0; sem essas criações no log |
| `graphicsPipelineLibrary` | 1 | 1 |
| `presentId` / `presentWait` | 1 / 1 | 1 / 1 |
| `bufferDeviceAddress` | 1 | 1 |
| `descriptorIndexing`, runtime array, partially bound | 1 | 1 |
| `robustBufferAccess2`, `nullDescriptor` | 1 | 1 |

Outros 18 campos booleanos diferem no dump de criação: Quasar=1/Samsung=0:
`depthBiasControl`, `depthBiasExact`, `floatRepresentation`,
`fragmentShaderPixelInterlock`, `fragmentShaderSampleInterlock`,
`khrLoadStoreOpNone`, `leastRepresentableValueForceUnormRepresentation`,
`maintenance6`, `memoryPriority`, `multiDraw`, `rectangularLines`,
`samplerFilterMinmax`, `shaderFloat64`, `shaderResourceMinLod`,
`shaderResourceResidency`, `smoothLines`, `storagePushConstant16`, `wideLines`.
São features selecionadas no device, não prova de que cada uma foi usada pelo GTA.
Não reduzir o A/B a uma única diferença de anúncio.

**ANALYZED:** DXVK upstream v2.7.1 habilita descriptor buffers em Auto para
`VK_DRIVER_ID_MESA_RADV`, entre outros IDs. Isso explica um mecanismo possível
de seleção diferente; não prova identidade de fonte do fork GPLAsync.
[Gate upstream](https://github.com/doitsujin/dxvk/blob/v2.7.1/src/dxvk/dxvk_device_info.cpp#L428).

Na fonte Mesa aplicada, descriptor buffers são anunciados. O caminho
`radv_get_buffer_memory_requirements` força tipos 32-bit para seus heaps;
`radv_CmdBindDescriptorBuffersEXT`/offsets alimentam as VAs usadas nos shaders,
e o winsys verifica o high32 para BOs `RADEON_FLAG_32BIT`. Não capturamos a VA
real dos heaps pelo Wrapper nem encontramos nesta leitura um bug demonstrado.
O probe P7.2 de array/dynamic descriptors usa descriptor sets tradicionais:
**não provou `VK_EXT_descriptor_buffer`**. BDA=1 nos dois não elimina diferenças
de memória/endereçamento, nem autoriza mudar winsys/layout por hipótese.

BCn via GPU do Wrapper também está ligado; os limites nativos de compute-image
wave32 do P7.2 continuam relevantes como hipótese separada, sem conexão
demonstrada com estes dois hangs. Não foi aplicado force-wave64 global.

## Próximo A/B controlado — ainda NOT TESTED

Primeiro mudar **somente descriptor buffers**, mantendo Quasar 0017/r2,
auto, async/GPL, Proton, resolução e o mesmo ponto do jogo:

```text
Variável: DXVK_CONFIG
Valor:    dxvk.enableDescriptorBuffer = False
```

No campo de valor do app, não adicionar aspas externas. Alternativa: a linha
`dxvk.enableDescriptorBuffer = False` no `dxvk.conf` efetivamente lido.
Preservar opções existentes; `DXVK_CONFIG` aceita opções separadas por `;`.
O [parser upstream](https://github.com/doitsujin/dxvk/blob/v2.7.1/src/util/config/config.cpp#L1649)
lê o arquivo primeiro, depois o ambiente; a
[opção oficial](https://github.com/doitsujin/dxvk/blob/v2.7.1/dxvk.conf#L481)
permite desativar essa feature.

Aceitar o teste apenas se o log mostrar configuração efetiva e
`descriptorBuffer : 0`; executar além do reset D3D9 e da janela que antes
falhou. Comparar frames/device loss, repetir e restaurar o baseline para
confirmar causalidade. Mesmo se passar, registrar inicialmente como contorno
scoped, não como correção do ICD nem prova global de descriptor buffers.

Se ainda falhar: restaurar o baseline e testar separadamente auto × opaque;
depois GPL e caminhos de imagem/BCn, um fator por rodada. Não desligar tudo
ao mesmo tempo. Um probe nativo mínimo de descriptor buffers pode separar
driver de Wrapper, mas não substitui este A/B do jogo.

Não mudamos nem reiniciamos o jogo/contêiner, não limpamos caches/logcat e não
instalamos driver. O teste acima precisa de um novo lançamento configurado;
editar ambiente não afeta o processo já iniciado.

## Evidência local, acesso e privacidade

Logs UID 10379 de `main,system,crash`; completos mantidos somente nos outputs
ignorados. Este relatório não publica ENV/configuração privada integral.

| Arquivo local em `quasar/` | Linhas / bytes | SHA-256 |
| --- | --- | --- |
| `build-gta-sa-dxvk-info-20261001-1850/gamenative.log` | 12284 / 1770051 | `7f56ddcd5a9a1c17bcb7de07f434e34704c90ba6d30c6f76f78651ac5f57dca8` |
| `build-gta-sa-stock-ab-20261001-1853/gamenative.log` | 6005 / 728225 | `fa94dca461b497443c462a1cc589454a3cfe6131aa1e20fc017a9c8f63785393` |
| `build-gta-sa-final-ab-20261001-1900/gamenative.log` | 279 / 33706 | `025f26782501d4e8b3bdcfc497baee457eee78476a9a7fd92179111b321ed0ab` |

O último arquivo é snapshot `logcat -d`, não terceiro lançamento independente.
Capturas anteriores sobrepõem backlog; não somar linhas como eventos distintos.
`dmesg` foi negado pelo Android, buffer kernel não retornou mensagens, e os
buffers system/crash disponíveis não trouxeram um fault SGPU correspondente.
**Kernel fault/reset: NOT OBSERVED com esse acesso, não descartado.**
As capturas encerraram; nenhum monitor persistente fica ativo.

Workspace e mirror são o mesmo checkout por junction. Documentação atualizada;
série 0001–0017, ICD, ZIP e atribuição scoped p71e/S721B preservados.
As regressões nativas anteriores não foram reexecutadas nesta rodada de logs;
seus resultados históricos continuam com o escopo original. Não promovemos
a rodada a PASS de gameplay ou CTS.
