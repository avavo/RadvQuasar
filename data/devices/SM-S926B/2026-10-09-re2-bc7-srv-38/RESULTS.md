# RE2 DX11 — `createShaderResourceView failed` (BC7) e 0045

2026-10-09, SM-S926B `RQCWC05E23D`, Winlator vanilla (`com.winlator.vanilla`),
DXVK `v2.7.1-1-gplasync`, Wrapper do Winlator + `VK_LAYER_BCN_BCnLayer`
(`ENABLE_BCN_COMPUTE=1`, `BCN_COMPUTE_AUTO=1`, `WRAPPER_EMULATE_BCN=3`,
`RADV_XCLIPSE_DRIVER_ID=samsung` no contêiner). Driver no jogo: extensions250.

## Sintoma

Resident Evil 2 (build DX11, `re2.exe` 2019-12) para no carregamento com o
diálogo do RE Engine ([captura](raw/re2-dx11-error-screen.png)):

```
renderdevicedx11.cpp 5228  createShaderResourceView failed. HRESULT=0x80070057, Invalid parameter.
```

O log do Winlator ([raw/winlator-logs](raw/winlator-logs/)) mostra a recusa do DXVK:

```
err:   D3D11: Cannot create shader resource view:
err:     Resource type:   3      (TEXTURE2D)
err:     Resource usage:  8      (SHADER_RESOURCE)
err:     Resource format: 98     (DXGI_FORMAT_BC7_UNORM)
err:     View format:     98
```

A execução de 2026-10-07 06:39 já tinha o mesmo erro. Ou seja, não foi
regressão do extensions250.

## Causa

O DXVK 2.7.1 só lê recursos de formato em `VkFormatProperties3`
(`DxvkAdapter::getFormatFeatures`). A SRV de uma textura BC7 mutável só passa
se o BC7 tiver `SAMPLED_IMAGE` ali (`D3D11CommonTexture::CheckViewCompatibility`).

A sonda nova [`vk-format3-probe`](../../../../quasar/tools/vk-format3-probe.c) foi
rodada pelo Wrapper com o ambiente do jogo, com e sem a camada BCn
([wrapper-only](raw/format3/wrapper-only.log), [game-layers](raw/format3/game-layers.log)).

| Consulta | BC1–BC3 | BC4–BC7 |
| --- | --- | --- |
| `vkGetPhysicalDeviceFormatProperties` (legada) | `0x1d401` (nativo) | `0x9401`, respondido pelo próprio Wrapper |
| `...FormatProperties2` / `VkFormatProperties3` | `0x1d401` / `0x60000001d401` | **`0` / `0`**: o Wrapper repassa ao ICD, que não decodifica BC4–BC7 (0015) |
| `...ImageFormatProperties2` (mutável, sampled) | `VK_SUCCESS` | `VK_SUCCESS`, respondido pelo Wrapper |

Resultado: o DXVK cria a textura BC7 (a consulta de imagem passa) e depois recusa a SRV.
A camada BCn não muda nada nessas respostas.

## Correção — 0045 (driver)

[`0045`](../../../../quasar/radv-integration/mesa-26.3-devel/wrapper-bc-features-20261009/README.md):
no 940, com `libvulkan_wrapper.so` carregado, emulação BC própria desligada e
`WRAPPER_EMULATE_BCN` > 0 (ausente = 3), `vkGetPhysicalDeviceFormatProperties2`
passa a informar para BC4–BC7 a mesma resposta legada do Wrapper (`0x9401`).
Muda só o valor informado. Nada muda em BC1–BC3, no ICD direto, com
`RADV_XCLIPSE_BC_EMULATION=1` ou com `WRAPPER_EMULATE_BCN=0`.
`RADV_XCLIPSE_WRAPPER_BC_FEATURES=0` desliga.

## Medições no S926B

SO final `fca484db…`. As execuções `new-*`/`pattern-new01` usaram o build
anterior `fbac3971…`, que difere só num comentário.

| Teste | extensions250 | extensions250-r1 (0045) |
| --- | --- | --- |
| Properties3 BC4–BC7, Wrapper modo 3 | `0` → SRV recusada | `0x9401` → `CONSISTENT` ([final-bcn3](raw/format3/final-bcn3.log)) |
| Modos 1/2 | — | `0x9401`, `CONSISTENT` |
| Modo 0 | `0` | `0`, inalterado ([final-bcn0](raw/format3/final-bcn0.log)) |
| BC1–BC3, todos os modos | `0x60000001d401` | idêntico |
| ICD direto (sem Wrapper) | BC4–BC7 sem suporte | idêntico ([antes](raw/format3/direct-extensions250.log)/[depois](raw/format3/direct-extensions250-r1.log)) |
| `vk-bcn-pattern-probe` pelo Wrapper + camada (6 formatos × tight/padded/mip) | BC1–BC3 9/9 PASS; BC4/5/7 9/9 FAIL na consulta (`bcn_queries=FAIL legacy 0x9401 modern3 0x0`) | **18/18 PASS** ([final01](raw/pattern-final01/)) |
| Erro máximo | BC1–BC3 ≤2 | BC1–BC3 ≤2 com `exact_diff` idêntico ao extensions250; BC4/BC5 ≤1; **BC7 exato** |
| Contadores de erro da GPU | estáveis | estáveis |

Replay `--profile extensions250-r1`: 42 patches/121 arquivos PASS
([json](replay-extensions250-r1.json)). Antes do 0045, a árvore batia com o
extensions250 ([json](raw/replay-extensions250-tree.json)).

A sonda acima usou o upload `legacy` (`vkCmdCopyBufferToImage`), padrão do
`vk-bcn-pattern-probe`. O DXVK usa `copy2`; veja a segunda rodada abaixo.

## Segunda rodada — RE2 com o r1 (relato do usuário + logs)

**O erro da SRV sumiu:** o jogo abre, mostra título, menu de configurações
iniciais e entra na primeira cutscene ([capturas](raw/winlator-logs-r1/)).
Problemas restantes:

- **Texturas em listras/sumidas** ([título](raw/winlator-logs-r1/r1-titulo-listras.png))
  e **cutscene branca** ([captura](raw/winlator-logs-r1/r1-cutscene-branca.png)).
- **"Crash":** às 20:50:19 o `lowmemorykiller` do Android matou o processo
  do Winlator (`killinfo [20392,10459,0,…]`, adj 0, foreground), com a RAM
  em 9,8/10,9 GB ([trecho do logcat](raw/winlator-logs-r1/lmk-kill-excerpt.txt)).
  O log do Wine termina sem exceção ([log](raw/winlator-logs-r1/re2_2026-10-09_20-48-55.txt)).
  Não foi o driver nem a GPU.

### Causa das listras: camada BCn do Winlator vanilla

Com o ID Samsung (0024) a `VK_LAYER_BCN_BCnLayer` instalada
(`imagefs/usr/lib/libbcn_layer.so`, sha `6ab82018…`, sem a string
`CmdCopyBufferToImage2`, equivalente à `9236231`) emula BC4–BC7 sempre: troca
a imagem por RGBA8/RGBA8_SNORM/RGBA16F e decodifica só no `vkCmdCopyBufferToImage`
legado. O DXVK 2.7.1 sobe texturas com `vkCmdCopyBufferToImage2`, então os
blocos crus caem na RGBA8. É a mesma classe do Cuphead (BC3), agora em BC4–BC7.
A camada também mapeia BC1–3/BC7 **sRGB → RGBA8 UNORM**, e a expansão para
RGBA8/RGBA16F gasta 4–8× a memória do BCn, o que contribui para o kill.

| Sonda pelo Wrapper + camada, upload `core` (como DXVK) | Resultado |
| --- | --- |
| Camada instalada, BC1/BC3 (nativos) | PASS, números idênticos ao legacy |
| Camada instalada, BC4/BC5/BC7 | **FAIL, 100% dos texels** (`actual` = bytes de bloco) ([core01](raw/pattern-core01/)) |
| Camada desligada, só o Wrapper (modo 3) | BC3 PASS; BC7 a sonda nem cria a imagem (o Wrapper anuncia BC7 numa consulta e nega em outra) ([wr-core](raw/pattern-wr-core/)) |

### Camada 0003 (proposta, **não instalada**)

[`packages/bcn-layer/0003-dxvk-transfer-src.patch`](../../../../packages/bcn-layer/0003-dxvk-transfer-src.patch)
sobre `20a3411` + 0001 + 0002. A 0002 (já existente) trata `copy2` core/KHR,
substituta sRGB real, SNORM e consultas coerentes, mas recusava imagens BC com
`TRANSFER_SRC`, e o DXVK cria todas as texturas assim (consulta de imagem
`-11`). A 0003 aceita `TRANSFER_SRC` e intercepta cópias que saem de imagens
emuladas: substituta→substituta de mesmo tamanho de texel passa; para buffer ou
para formato não comprimido, a cópia é descartada com log, em vez de escrever
4–8× fora do destino. Build `quasar/build-bcn-layer-0003-20261009`, sha
`be2347dd…`, testado num diretório privado (instalada não foi tocada).

| Sonda, Wrapper + camada 0003, driver r1 | Resultado |
| --- | --- |
| Consulta tipo DXVK (mutable, TRANSFER_SRC) BC4–BC7 | aceita, `CONSISTENT` |
| `core`: 13 formatos × tight/padded/mip | BC4/4sn/5/5sn/6u/6s/7/7s **PASS** (BC7, BC6H, SNORM exatos); BC1–BC3 nativos com números idênticos à camada antiga ([l3-core](raw/pattern-l3-core/)) |
| `legacy` e `KHR` (BC3/5/6u/7/7s) | 30/30 PASS ([legacy](raw/pattern-l3-legacy/), [khr](raw/pattern-l3-khr/)) |
| unaligned, 1×1, imagecopy BC→BC, array, volume, swizzle, float | PASS ([extra](raw/pattern-l3-extra/)) |
| `blockcopy` (imagem não comprimida → BC) | FAIL esperado: cópia descartada pela proteção |
| Contadores de erro da GPU | estáveis em todas |

BC1_SRGB/BC3_SRGB nativos ficam até 4 níveis do gabarito de CPU, idênticos
byte a byte com a camada antiga e com a 0003. É a diferença de precisão do
decodificador sRGB do hardware, igual à do Samsung.

### BC4–BC7 nativos no 940: não

Build de diagnóstico (fonte revertido depois) expondo BC4–BC7 sem emulação,
sonda direta no ICD: BC4/4sn/5/5sn/6u/6s/7/7s **todos zero** (100% dos
texels); BC1 controle PASS; contadores estáveis ([logs](raw/native-bc47-diag/)).
O texture unit do 940 não decodifica BC4–BC7 com os códigos de formato do RADV.

### Ideia "como o Turnip" (pedido do usuário, não implementada)

Com `driverID` Turnip a camada e o Wrapper não emulam nenhum BCn. Para isso
funcionar no 940, o ICD teria de decodificar BC4–BC7 sozinho (0030/0031, fora
do perfil desde o Cuphead). Custos levantados: o DXVK liga `tilerMode`
(`preferRenderPassOps`), o vkd3d-proton aplica workarounds de Turnip, e o
Wrapper deixa de aplicar os ajustes que faz só para o ID Samsung
(`dynamic_rendering_unused_attachments` falso, `maxPushConstantsSize` 256,
`maintenance5`). O usuário encerrou a sessão aqui.

## Limites

- Com a camada instalada atual, RE2 + r1 continua com texturas erradas: o 0045 tira o erro da SRV, mas não corrige a camada.
- A 0003 não foi instalada nem testada no jogo. A instalação é uma troca de arquivo do launcher (backup + `imagefs/usr/lib`), que se perde se o Winlator reinstalar o imagefs.
- Memória: mesmo com uma camada correta, BC4–BC7 expandidos gastam 4–8×. No RE2, baixar a qualidade de textura.
- O modo 0 continua com a discrepância antiga: nesse modo a consulta legada do Wrapper ainda anuncia BC4–BC7, mas ele não emula. Isso foi deixado como está de propósito.

Pacote: `AMD_RADV_Quasar_v0.2.5_extensions250-r1.zip` (Downloads do PC e
`/sdcard/Download`), 4.185.457 bytes, SHA256 `683ad120…49ceef`.
