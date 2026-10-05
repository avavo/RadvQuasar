# 0028 — lifetime de preâmbulos

Aplicar sobre 0001–0027; entra no geom6. A recriação de rings/preâmbulos
liberava BOs antigos enquanto CS ainda os referenciavam. Aguarda a fila
antes de liberar/substituir, propagando falhas; não é wait-idle após cada
submit ou aumento de timeout. O patch altera o caminho de update da queue.
[Sequência causal e regressão](../../../../data/devices/SM-S926B/2026-10-05-rdr2-preamble-0028-25/RESULTS.md).

Geometria, scratch e regressão passaram. O RDR2 geom6 ainda travou sem novo
page fault; não declarar estabilidade geral. `diag-rdr2-lt1.patch` é addon
completo separado sobre 0001–0028, com marcadores e recorder.
