# 0030 — BC4–BC7 internos no Xclipse 940

Aplicar depois de 0001–0029 sobre Mesa `e1f3f372` (`26.3.0-devel`).
Pacote: geom8 = geom7 + 0030 + 0031. Não inclui camada BCn externa ou recorder.
[Resultados e A/B](../../../../data/devices/SM-S926B/2026-10-05-bcn-0030-28/RESULTS.md).

## Causas e correção

- **PROVEN:** `radv_CmdCopyBufferToImage2` encaminhava BC4–BC7 para o decoder ETC2.
  O 0030 chama `radv_meta_decode_bc` e registra seu flush, como os outros uploads BCn.
  Corrigir somente esse encaminhamento fez SNORM, BC6H e BC7 sRGB passarem.
- **PROVEN:** BC4→BC3 entregava vermelho no canal alfa; BC5→EAC permanecia zero no
  940; BC7→BC3 recodificava com perda (erro máximo 163/255 na sonda). Os planos
  passam a ser R8 UNORM, RG8 UNORM e RGBA8 UNORM. O shader UNORM recebe os casos
  RGTC. SNORM, BC6H e BC7 sRGB mantêm seus planos decodificados existentes.
- **PROVEN:** imagem não comprimida→BCn passava ao decoder o extent da origem,
  em blocos, em vez do extent convertido da imagem destino, em texels. Só 1/16
  da região era decodificado. Usar `dst_extent` fez o teste isolado passar.
- A emulação passa a vir ligada **somente no 940**. `RADV_XCLIPSE_BC_EMULATION=0`
  ou `debug.radv_xclipse_bc_emulation=0` continua disponível. BC1–BC3 permanecem
  nativos. Não se força `textureCompressionBC`: o feature segue a emulação real.

O diff altera quatro arquivos: `meta/radv_meta_copy.c`, `radv_formats.c`,
`radv_physical_device.c` e `src/compiler/glsl/bc_decoder.glsl`.
Não muda ACO, PM4, timeouts, driverID ou configurações do launcher.
Replay de 30 patches: PASS, 109 arquivos iguais à árvore compilada.

## 0031 — desempenho do decoder

Especializa por formato e estatísticas, com chave de cache completa; logging
desligado elimina o histograma no shader. Não cria a LUT EAC quando não há
carrier EAC. O controle `RADV_XCLIPSE_BC_SPECIALIZE=0` mantém o shader genérico.
Não altera planos/valores, barreiras ou workaround de hang.
Replay de 31 patches: PASS, 109 arquivos iguais à árvore compilada.
[Medições e limites de FPS](../../../../data/devices/SM-S926B/2026-10-05-performance-0031-29/RESULTS.md).

## Validação e limites

276/276 casos BC4–BC7 na GPU, sem Wrapper ou camada externa, em uploads
legacy/core/KHR: tight, padding, offset, mip, 1×1, cópias imagem→imagem e
blocos→imagem, arrays, 3D, swizzles, estado compute e leitura float.
BC6H float bate exatamente com o decoder CPU Mesa, inclusive valores >1 e
negativos; BC4/BC5 SNORM também preservam negativos. BC7 UNORM é byte-exato;
UNORM RGTC e sRGB admitem até 1 nível de arredondamento no readback RGBA8.
Os seis contadores SGPU permaneceram em zero.

BC1–BC3 usam controle Samsung byte a byte, não a tolerância do gabarito CPU.
O gabarito CPU não reproduz exatamente a precisão do decoder nativo sRGB;
os resultados iniciais dessa comparação foram preservados, não ocultados.

Custos aproximados, antes de alinhamento/mips: BC5 passa de 2 para 3 bytes/texel
somando original+plano; BC7 de 2 para 5. BC4 continua aproximadamente 1,5;
BC6H continua aproximadamente 9. Não há medição de FPS desta mudança.

**Atualização:** usuário testou RDR2/geom8 e relata mesmo visual/FPS do lt2;
perf1 voltou ao erro gfx. [Logs e limites](../../../../data/devices/SM-S926B/2026-10-05-rdr2-benchmark-geom8-perf1-30/RESULTS.md).
Isto corrige os formatos nas sondas, não prova
que todos os artefatos do RDR2 vêm deles. Xclipse 920/530, CTS e formatos/casos
fora da matriz não recebem PASS por extrapolação.

[0032 ASTC](../bcn-astc-20261005/README.md) é candidato separado e opt-in,
sem transferência dos PASS daqui, sem achatar BC6H/SNORM nem promover modo 2.
