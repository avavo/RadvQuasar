# RE Engine: BCn interno, ASTC e coleta de memória

## Atualização r7

Aplicar 0047–0056 após 0046. Replay de dez patches/dezoito arquivos
reproduziu o fonte r7 compilado após normalização LF.

- **0054:** encoder ASTC com ajuste de endpoints/cor/alpha, controle da
  ordem após quantização e candidato BC5 com cinco níveis de pesos.
- **0055:** BC5 UNORM e BC7 2D em ASTC 4×4 por padrão; BC4 permanece R8,
  BC5 SNORM RG8 e BC6H RGBA16F. Não muda BC1–BC3.
- **0056:** views mutáveis BC7 UNORM↔sRGB respeitam a transferência
  solicitada também no fallback RGBA8.

[Pacote r7](../../../../packages/quasar940-adrenotools/reengine-fix-r7/README.md)
e [resultados atuais](../../../../docs/investigations/re2-r7-bcn-astc-20261010.md).
O DX12 abriu com r7, mas os defeitos de materiais persistiram segundo
o usuário. Testes de transcode não encerram a validação do jogo.

## Histórico r6

Aplicar após a base r2/0046, na ordem 0047–0053. Replay de sete
patches/dezoito arquivos reproduziu o fonte r6 compilado (normalização LF).

- **0047:** reaplica 0030/0031 sobre 0046: BC4/5 em R8/RG8 exatos,
  BC6H em RGBA16F, BC7 em RGBA8/sRGB; copy2 e cópias entre imagens.
  BC1–BC3 continuam no caminho nativo. Especialização remove trabalho
  de diagnóstico dos shaders quando logging está desligado.
- **0048:** reaplica 0032 com `RADV_XCLIPSE_BC7_ASTC=1` para limitar
  a compressão BC→ASTC a BC7 2D, mantendo BC4/5 e HDR exatos.
  ASTC fica desligado por padrão. Encoder com perdas: testes BC7 não
  são byte-exatos, e o jogo conserva defeitos visuais remanescentes.
- **0049:** coleta de requisitos de imagem e alocações Vulkan, opt-in
  com `RADV_XCLIPSE_MEMORY_TRACE=1` e caminho absoluto em
  `RADV_XCLIPSE_MEMORY_TRACE_FILE`. Arquivo append, nenhum trabalho por
  draw nem estatísticas extras no shader. Não conta imagens temporárias
  de maintenance4. Requer retirar/desligar as variáveis após a coleta.
- **0050:** exclui coleta de memória/caminho de saída e controles de
  sincronização sem efeito em shaders da identidade do cache persistente.
- **0051:** corrige o cache de registrador depois da escrita crua Samsung
  no binning, restaurando o estado raster do aplicativo antes do draw.
- **0052:** flush DB/HTILE completo opt-in em barreiras, para investigar a
  sombra que reaparece ao pausar a cutscene. `RADV_XCLIPSE_DEPTH_SYNC=1`.
- **0053:** layout compacto opt-in nos dois planos BC7/ASTC 2D, usando
  a preferência 4KiB existente no Addrlib. `RADV_XCLIPSE_BC7_COMPACT=1`.
  Não altera encoder/blocos/mips. Os controles de layout no PC estimam
  ~89 MiB a menos nos requisitos BC7 da coleta r5, sem medição física.

Para usar o decoder interno sob o Wrapper:
`DISABLE_BCN_COMPUTE=1 WRAPPER_EMULATE_BCN=0`.
Não substituir `libbcn_layer.so`. A configuração do atalho seleciona o
ICD e evita emulação duplicada. A base mantém driverID Samsung.

Parser: `quasar/tools/summarize-radv-memory-trace.py`. Requisitos somados
de imagens não equivalem a RAM física; alocações backing são registradas
separadamente. A primeira implementação via logcat perdeu eventos e foi
substituída por arquivo; somente a implementação final integra 0049.

[Testes e limites](../../../../data/devices/SM-S926B/2026-10-10-re2-dx11-bcn-41/RESULTS.md).
RAM/FPS melhoraram segundo usuário na r5, mas não estão encerrados.
Não promover a r5 como correção completa de qualidade ou estabilidade.

[r6 e plano de validação](../../../../packages/quasar940-adrenotools/reengine-fix-r6/README.md).
A r6 passou por sondas e chegou à partida DX11/DX12; ver o relatório do
pacote para os limites. Profundidade e compactação permanecem
opt-in; o padrão do workaround de hang permanece modo 1. A relação entre
o defeito de estado raster corrigido e o sintoma da cutscene está aberta.
