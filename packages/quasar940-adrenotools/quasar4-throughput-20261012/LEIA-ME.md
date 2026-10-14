# Quasar 4 Throughput — candidata Xclipse 940

Importe Quasar-v0.2.6-quasar4-throughput-AdrenoTools.zip no AdrenoTools/Winlator
e selecione **Quasar 4 Throughput**. ZIP com meta.json e vulkan.quasar.so na raiz.
Não precisa recompilar Wrapper nem configurar variáveis para esta otimização.
Wrapper/Wine continuam determinando o encaminhamento das extensões na rota Windows.

## Mudança de desempenho

Drena VS/PS/CS antes dos flushes timestamp CB/DB, em vez de depois de cada
draw/dispatch. Flushes extras de CB pixel/metadata ficam nos draws internos
meta. Barreiras Vulkan, PWS e dependências normais permanecem. Isso reduz
trabalho repetido; não força clocks e não ignora limites térmicos do sistema.
Override de diagnóstico da política anterior:
RADV_XCLIPSE_HANG_WA=1 RADV_XCLIPSE_CBFLUSH=all.

As quatro extensões privadas ABI v1 ficam ativas por padrão só no Xclipse 940.
Um override explícito RADV_QUASAR_EXPERIMENTAL_EXTENSIONS=0 ou a propriedade
debug.radv_quasar_extensions=0 ainda desativa. Hints HIGH/MAX exigem uso pela
aplicação; apenas anunciar extensões não aumenta FPS.

## Compatibilidade preservada

- RGB8 UNORM -> RGBA8 nos usos validados 2D optimal, uma amostra,
  sampled/transfer/host copy e flags=0. Quatro bytes/pixel; não amplia para
  storage, attachments, blit, sRGB/BGR, sparse/mutable ou AHB RGB8.
- P010 AHB com acesso CPU e layouts Samsung reconhecidos: nearest nos
  casos testados, até 1920x1080. GPU-only/layout desconhecido recusados.
  Decoders e câmeras reais continuam sem validação.
- Remove o anúncio de filtros lineares incorretos nos formatos afetados
  de 10/12 bits. Nearest permanece nos usos suportados.
- PVRTC continua sendo conversão externa; este driver não o anuncia.

## Validação

O binário deste ZIP corresponde ao hash das sondas de GPU no SM-S926B.
Draws e blend com readback/guardas, cópias/barreiras, dispatch chain,
host streaming, geometria, tessellation, scratch, texturas BC1/BC3 e API
QUASAR passaram. Stress de color/depth/barreiras por 120 segundos passou,
sem mudança dos contadores de falhas GPU durante as sondas.

Tempos sintéticos de GPU constam em artifact.json e nos resultados brutos.
**Ganho de FPS no Ghost não foi medido.** Não houve CTS nem teste longo de
jogos com esta candidata. Não declara correção das texturas ausentes no Ghost
ou dos materiais do RE2. Mantenha a build anterior para comparar/retornar.

## Fontes

Quasar4-throughput-source.zip inclui patches, perfil, SDK privado, fontes
Quasar, scripts, sondas, evidência de validação e licenças Mesa.
Base Mesa 26.3-devel e1f3f372c4a661cd0e71a0cdafc4d469d56ecf35.
Siga a ordem do profile.json; o delta de desempenho é o último patch.
