# 0024 (PROPOSTO) — driverID Samsung sob o Wrapper do Winlator

**Limite constatado em 06/10:** a camada BCn do Winlator vanilla testado usa
nome, não driverID. O 0024 continua preservado, mas sozinho não basta para
essa biblioteca. [0039](../wrapper-device-name-20261006/README.md) acrescenta
Xclipse 940 ao nome. O relatório abaixo descreve a pilha Ludashi de 03/10;
não generalizar seu predicado para todas as versões de camada/launcher.

Aplicar depois de 0001–0023 sobre Mesa `e1f3f372`. Um arquivo, `radv_physical_device.c`.
Só atua no Xclipse 940.

## Problema

O Wrapper do Winlator (`libvulkan_wrapper.so`, a ICD que carrega este driver via
adrenotools) e a camada BCn que os launchers instalam junto (`VK_LAYER_BCN_BCnLayer`)
escolhem a emulação BCn **só pelo driverID**. Só `VK_DRIVER_ID_SAMSUNG_PROPRIETARY` mantém
BC1–BC3 nativos; com o ID do RADV, os dois emulam BC1–BC3, e as duas emulações quebram o
upload do DXVK 2.x:

- a camada distribuída pelo Ludashi (equivalente a leegao/bcn_layer `9236231`) não
  intercepta `vkCmdCopyBufferToImage2`, e os blocos BC3 crus caem na imagem RGBA8
  substituta. Foi o glitch do Cuphead;
- o caminho de CPU do Wrapper falha com copy2, com padding e com mips, e derrubou o
  probe uma vez.

Corrigir a camada não persiste: recriar o container no Ludashi reextraiu a camada antiga
e o glitch voltou. [Evidência](../../../../data/devices/SM-S926B/2026-10-03-cuphead-bcn-layer-14/RESULTS.md).

## Correção

Com `libvulkan_wrapper.so` carregado no processo (via `dl_iterate_phdr`), o 940 reporta
`VK_DRIVER_ID_SAMSUNG_PROPRIETARY`. Fora do Wrapper, como em apps nativos e nos testes
deste repositório, o ID continua `VK_DRIVER_ID_MESA_RADV`. `driverName` continua "radv".

`RADV_XCLIPSE_DRIVER_ID`, ou a propriedade `debug.radv_xclipse_driver_id`, com valor
`radv` ou `samsung`, força um dos dois. O driver imprime uma vez por processo:
`radv: Xclipse 940 driverID=<id> (<motivo>, RADV_XCLIPSE_DRIVER_ID)`.

O texture unit do 940 decodifica BC1–BC3 igual ao driver da Samsung: readback bit a bit
idêntico no SM-S926B. Com o ID Samsung, a pilha do Winlator trata o Quasar como o stock:
BC1–BC3 nativos, BC4–BC7 emulados pela camada, com o mesmo defeito de copy2 que o stock
tem com essa camada.

## O que mais lê o driverID (revisado)

- **Wrapper:** além do BCn, só tem regras para Qualcomm e ARM.
- **DXVK 2.3/2.7.1:** RADV liga só heurísticas, como lifetime tracking em 32 bits,
  depth-stencil copy, descriptor buffer padrão no 2.7 e float emulation strict no D3D9.
  Com o ID Samsung fica igual ao stock.
- **VKD3D-Proton:** com o ID Samsung liga os workarounds de tiler e deixa de assumir
  readback sincronizado e robustez de RADV, ou seja, fica mais conservador. Os fixes de
  RADV que ele tem valem para versões abaixo de 26.2; o Quasar é 26.3.

## Testes (SM-S926B, 2026-10-03)

Pacote `AMD_RADV_Quasar_v0.2.3_visual5.zip` = 0001–0022 + 0023 + 0024. Replay da série:
24 patches, 105 arquivos, PASS. SO sha256 `2e6548e0…5b4ea0c`.

- Camada **original** do Ludashi + Wrapper `WRAPPER_EMULATE_BCN=3`, sem variáveis extras:
  BC1/BC3 tight/padded/mip, legacy e core, idênticos ao stock em `wrong`, `max_delta` e
  primeiro valor. BC7 core falha nos dois drivers (defeito da camada); no stock gerou page
  fault.
- Regressão padrão sem Wrapper (`driverID=radv`): 220/220 readbacks idênticos à
  referência 0019, triângulo 3/3, opaque/nativeDMA, AHB 14/14, memória 4 rounds e 32/32
  imagens, counters de GPU estáveis.
- Cuphead no jogo, com o Ludashi de fábrica (container recriado, camada original,
  `WRAPPER_EMULATE_BCN=3`): `driverID=samsung (Wrapper loaded)`; tela de título correta a
  155 FPS, sem listras. Cerca de 6 min de jogo sem DEVICE_LOST, counters de GPU estáveis
  (0023 no Cuphead/S926B).
