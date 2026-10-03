# Cuphead visual — causa e correção, 2026-10-03

Estado: **causa PROVEN, corrigido no driver (visual5 / 0024) e validado no jogo** com o
Ludashi de fábrica. Só Cuphead. O defeito está na camada Vulkan BCn e no Wrapper do
launcher; a correção distribuível é o driver reportar o driverID Samsung sob o Wrapper
(ver "Correção no driver" no fim). As seções intermediárias registram o caminho, que
passou pela camada.

## Causa

Cadeia no Ludashi: DXVK → loader → `VK_LAYER_BCN_BCnLayer` (`libbcn_layer.so`,
[leegao/bcn_layer](https://github.com/leegao/bcn_layer), MIT) → Wrapper → driver.

1. Com `BCN_COMPUTE_AUTO=1`, `is_supported_bcn_format` só deixa BC1–BC3 nativos
   quando `driverID == VK_DRIVER_ID_SAMSUNG_PROPRIETARY` (21). Em qualquer outro
   driver — Quasar é RADV, driverID 3 — a camada emula BC1–BC7: `CreateImage`
   troca a imagem BCn por uma imagem descomprimida (RGBA8 para BC3).
2. A camada instalada intercepta só `vkCmdCopyBufferToImage`. O
   `vkCmdCopyBufferToImage2` passa direto para o driver, que copia os blocos BC3
   crus para a imagem RGBA8.
3. O DXVK 2.x faz upload com `vkCmdCopyBufferToImage2`. O d3d11.dll 2.3-1-gplasync
   instalado referencia `vkCmdCopyBufferToImage2` e `vkQueueSubmit2`, sem
   aliases `KHR`. O DXVK 1.10.3 usa a função antiga, por isso abria correto.
4. No stock, BC3 fica nativo pela exceção do driverID, e o caminho de cópia não importa.

A textura capturada pelo visual4 no passe `20ff…` já tinha listras coloridas e
bytes com estrutura de bloco BC3 lidos como RGBA8. Isso é consistente com o item 2.

O binário instalado (sha256 `cbea367d…722327`, 1 086 848 bytes) exporta os mesmos
hooks `BCnLayer_*` que o build do commit `9236231` (2026-01-06, "ignore BCn 1-3
on Xclipse"). O upstream corrigiu o caminho DXVK 2.x no commit seguinte com
código, `20a3411` (2026-05-27, "Add dxvk 2.x (Vulkan 1.3+) support from Submit2,
BindBufferMemory2, CmdCopyBufferToImage2"): +117 linhas em 6 arquivos.

## Evidência (S926B, uid da app via run-as, jogo fechado, contadores GPU inalterados)

Probe [`vk-bcn-pattern-probe`](../../../../quasar/tools/vk-bcn-pattern-probe.c),
upload `legacy` / `core` (`vkCmdCopyBufferToImage2`, instância 1.3) / `khr`, via
loader + Wrapper + camada, script [`run-bcn-layer-ab.sh`](../../../../quasar/scripts/run-bcn-layer-ab.sh).
Resumo por execução em [`raw/probe-logs-summary.txt`](raw/probe-logs-summary.txt) (arquivos em `raw/probe-logs.tar.gz`) e logs completos em
[`raw/probe-logs-full.tar.gz`](raw/probe-logs-full.tar.gz); cada execução registra
o caminho da biblioteca da camada efetivamente carregada.

| Driver | Camada | legacy | core | khr |
| --- | --- | --- | --- | --- |
| Samsung | instalada | BC3 nativo* | igual a legacy | igual a legacy |
| Quasar | instalada | PASS wrong=0 | **FAIL 16384/16384**, max_delta 255 | FAIL 16384/16384 |
| Quasar | build 9236231 (controle) | PASS wrong=0 | **FAIL 16384/16384** | FAIL 16384/16384 |
| Quasar | build 20a3411 (fix) | PASS wrong=0 | **PASS wrong=0** | FAIL 16384/16384 |
| Samsung | build 20a3411 | BC3 nativo* | igual a legacy | igual a legacy |

\* Samsung: `wrong=1567 max_delta=2` (tolerância do oracle 1), idêntico nas três
APIs e nas duas camadas. É precisão do decodificador nativo, não um defeito de cópia.

O controle 9236231, compilado com o mesmo toolchain do fix, reproduz exatamente
a camada instalada. Assim, a única diferença entre FAIL e PASS no caminho
`core` é o commit `20a3411`. **PROVEN** no cenário delimitado.

Matriz com o fix no Quasar, BC1/BC3/BC4/BC5/BC7 × tight/padded/mip:

- legacy: 15/15 PASS
- core: 15/15 PASS
- guard violations: 0
- khr: 0/15, esperado (ver limites)

## Correção aplicada

`libbcn_layer.so` do Ludashi substituída por um build de `20a3411`, com as flags do
Makefile upstream e o NDK r29, o mesmo clang 21.0.0 do binário instalado.
Script: [`build-bcn-layer.sh`](../../../../quasar/scripts/build-bcn-layer.sh).

- Novo: sha256 `a0517785da05739925234b4d948c5faf3ae81a89ea810f33e4b625d20b9a236f`,
  1 603 200 bytes; libc++ estática, sem dependência de `libc++_shared.so`.
- Original preservado no aparelho:
  `/data/user/0/com.ludashi.benchmark/cache/quasar-bcn-backup/libbcn_layer.so.installed-9236231`.
- Controle 9236231: sha256 `dd3a6fba…c77d56`.
- SPIR-V gerado com glslangValidator: tamanhos iguais aos embutidos no binário instalado.

Para reverter: copiar o backup de volta para `files/imagefs/usr/lib/libbcn_layer.so`.
Uma atualização ou reinstalação do imagefs do Ludashi pode restaurar a camada
antiga; nesse caso, reinstalar o build `20a3411`.

## Igualar ao stock: BC1–BC3 nativos no Quasar

Depois da validação, o pedido foi dar ao Quasar o mesmo caminho do stock. O
Wrapper (`libvulkan_wrapper.so`, fork Mesa em `src/vulkan/wrapper/`) tem a mesma
regra da camada: no modo 3, só o driverID Samsung mantém BC1–BC3 nativos. Nos
outros drivers, o próprio Wrapper emula BCn na CPU. Liberar BC1–BC3 só na camada
(build `n-*`) mandou essas texturas para a emulação do Wrapper: FAIL com copy2,
com padding e com mips, e um crash (exit 139) em BC3 padded. Por isso o patch
[`0001-native-s3tc-radv.patch`](../../../../packages/bcn-layer/0001-native-s3tc-radv.patch)
só deixa BC1–BC3 nativos no RADV quando `WRAPPER_EMULATE_BCN=0`.

Matriz com o patch (BC1/BC3/BC7 × tight/padded/mip × legacy/core):

| Wrapper | Quasar BC1/BC3 | Quasar BC7 | Stock |
| --- | --- | --- | --- |
| modo 3 (Ludashi) | PASS wrong=0, mesmo caminho do `20a3411` | PASS | inalterado |
| modo 0 | idêntico ao stock em todos os casos* | PASS pela camada | inalterado |

\* Mesmos `wrong`, `exact_diff`, `max_delta` e primeiro valor divergente do stock:
BC1 264/546/42 com `0xff709ac6`/`0xffdea6ce`; BC3 1567/3141/202 com
`0x90393410`/`0x90ff8e9c`. É o mesmo decodificador de textura do Xclipse; a
diferença de até 2 níveis contra o oracle CPU é dele, nos dois drivers.

Instalado no Ludashi: sha256 `a5330bff2eab37d62334c2b0713839ecc325f7ae91af9e5e6e54a26222b4bc9c`
(`20a3411` + patch). Enquanto o container não definir `WRAPPER_EMULATE_BCN=0`, ele
equivale ao `20a3411` validado no jogo.

**Modo 0 no jogo: validado.** O ambiente do processo do Cuphead confirma
`WRAPPER_EMULATE_BCN=0`, `BCN_COMPUTE_AUTO=1`, `ENABLE_BCN_COMPUTE=1` e o driver
visual4. Com `debug.mesa.radv.debug=img`, o driver Quasar registrou 130 imagens
`BC3_UNORM` e 1 `BC1_RGBA_UNORM`
([contagem](raw/native-mode-image-formats.txt)). O log anterior, com a camada
convertendo, tinha 290 imagens e nenhuma BC. A tela de título renderiza correta a
92 FPS ([captura](capture/native-title.png)): na mesma região, o glitch media
\|dx\| 23.9 e perfil de colunas 18.2, contra 7.7 e 2.8 agora, que são bordas do
desenho. A propriedade de log foi desligada depois da captura.

## Validação no jogo

Mesma configuração da última reprodução do glitch: Ludashi, Proton 11, DXVK
2.3-1-gplasync, driver visual4 com o controle neutro (sem omissões), `dxvk.conf`
com GPL desligado. Só a camada mudou. `/proc/<pid>/maps` do Cuphead confirma a
camada do imagefs e `vulkan.quasar.so`. Usuário: "FUNCIONOU".

Áreas observadas: abertura e loading (ampulheta), opções, seleção de save, e
gameplay no chefe Botanic Panic, com background, personagens, HUD (HP/cartas)
e partículas (terra, raios, fumaça). Sem listras e sem imagem lavada; 60–143 FPS.
[Capturas](capture/).

Região central `x=[400,640) y=[130,290)`, na mesma tela de seleção de save:

| Captura | \|dx\| horizontal | \|dx\| do perfil de colunas |
| --- | --- | --- |
| Stock 2.3 (5 capturas) | 2.09–2.15 | 0.63–0.68 |
| Quasar com glitch (q2, shot, baseline) | 18.2–28.1 | 10.1–27.1 |
| Quasar + fix (`fix-03`) | 2.55 | 0.97 |

## Limites

- No stock, o probe khr com BC4/BC5/BC7 gerou page fault e hang de GPU
  (`GPF_S`/`GHG_S` 0→1): sem o hook, os blocos crus vão para a imagem RGBA8
  substituta, maior que o buffer. Mesmo buraco de alias abaixo.
- Aliases `…KHR` (`vkCmdCopyBufferToImage2KHR`, `vkQueueSubmit2KHR`,
  `vkBindBufferMemory2KHR`) não são interceptados, nem no HEAD upstream. O DXVK
  2.3 não os usa. Uma app em Vulkan 1.1/1.2 com `VK_KHR_copy_commands2` ainda
  falharia: classe compartilhada, registrada para 0.2.4.
- A mesma falha atinge qualquer jogo DXVK 2.x com texturas BCn no Quasar com
  essa camada, e no stock para BC4–BC7. Classe compartilhada: apenas registrada
  aqui; a validação de outros jogos fica fora da 0.2.3.
- Validação feita com o driver diagnóstico visual4 (0022 + diag6 + instrumentação
  neutra). A troca da camada independe do driver. O `dxvk.conf` temporário foi
  removido depois da validação; a próxima abertura usa a configuração padrão do DXVK.
- Não houve mudança no driver Quasar; a regressão 220/AHB do driver não se aplica.

## Correção no driver: visual5 (0023 + 0024)

Corrigir a camada não persiste: ao recriar o container, o Ludashi reextraiu a camada
original (sha `cbea367d…`) e o glitch voltou. Para quem só instala o driver, a correção
precisa estar no driver. A camada e o Wrapper decidem BCn só pelo driverID, então o
[0024](../../../../quasar/radv-integration/mesa-26.3-devel/wrapper-driver-id-20261003/README.md)
faz o 940 reportar `VK_DRIVER_ID_SAMSUNG_PROPRIETARY` quando `libvulkan_wrapper.so` está
carregado. Fora do Wrapper o ID continua RADV.

`AMD_RADV_Quasar_v0.2.3_visual5.zip` = 0001–0022 + 0023 (workaround de hang, mesmo
código do `quasar-0022-fixhang-s721b.zip`: as strings diferem do 0022+diag só pelo
`RADV_XCLIPSE_HANG_WA`) + 0024. Replay de 24 patches PASS. SO sha256 `2e6548e0…5b4ea0c`,
ZIP `5720b077…aad61a`.

- Camada original + Wrapper modo 3, sem variáveis: BC1/BC3 tight/padded/mip, legacy e
  core, idênticos ao stock ([resumo](raw/visual5-probe-summary.txt)). BC7 core falha nos dois
  drivers, que é o defeito da camada para BC4–BC7.
- Regressão sem Wrapper (`driverID=radv`): 220/220, triângulo 3/3, imports, AHB 14/14,
  memória 32/32, counters estáveis ([resumo](raw/visual5-regression-summary.txt)).
- **Cuphead:** container recriado, camada original, `WRAPPER_EMULATE_BCN=3`. O log mostra
  `driverID=samsung (Wrapper loaded)` e `hang workaround mode=1`. Tela de título correta a
  155 FPS ([captura](capture/visual5-title.png)), com métricas iguais às do modo nativo.
  Usuário: "PEGOU".
- **Sessão longa (hang 0023):** cerca de 6 min de jogo, log das 17:16 às 17:25, sem
  DEVICE_LOST. O fim do log é o fechamento pelo launcher (`SURFACE_LOST`, "X connection
  broken"). `GTO_S=0` e `GHG_S`/`GPF_S` inalterados em 54, contagem anterior vinda das
  falhas do driver stock com a camada antiga
  ([trecho do log](raw/visual5-cuphead-session-17-16.txt)). Antes, o 0022 puro perdia o
  device no Cuphead; o 0023 segurou sem o diag6.
