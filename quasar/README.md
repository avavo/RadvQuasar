# Quasar — módulo ativo

O candidato atual é [BC7 padrão BC3 / prioridade ASTC8](../docs/investigations/bc7-default-20261020.md),
com a correção do pico de preparação BCn. O pacote histórico [0.4.6 MM Memory r2](../packages/quasar940-adrenotools/quasar4-mm-memory-20261018/README.md)
foi baseado no R4 RE4 Auto e no [BC4–BC7 R4 concluído](../docs/investigations/bcn-r4-20261017.md).
[Padrões e variáveis](../docs/bcn-configuration.md) e
[revisão do r2](../docs/investigations/mm-memory-r2-review-20261019.md) registram
os caminhos opcionais de memória e suas pendências.
Graphics e compute geral usam RADV/NIR/ACO; o backend próprio NIR → XIR → Quasar
permanece restrito e opt-in. [Estado, configuração e limites atuais](../status/STATUS.md).

GPU integrada, quatro filas e proteção pelo heap DMA seguro Samsung foram
validados no SM-S926B. Todos os 16 BCn são exportados; BC4–BC7 por computação.
Matrizes cooperativas usam ALU de subgrupo, sem alegação de WMMA nativa.

[Build](BUILDING.md) · [Estado](../docs/current-status.md) · [Scripts](scripts/README.md)
· [Testes](tests/README.md) · [Ferramentas](tools/README.md)
· [Integração e histórico](radv-integration/README.md).

Mapas MGFX2, estado inicial 940, licenças e proveniência continuam preservados.
O perfil MAGELLAN isolado e as séries anteriores não são substituídos em silêncio.
