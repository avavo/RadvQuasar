# Quasar — módulo ativo

O perfil entregue é [Quasar 4 Paridade](radv-integration/magellan-quasar4-parity/README.md),
baseado na adaptação MAGELLAN 940 e na série Quasar 4. Graphics e compute geral
usam RADV/NIR/ACO; o backend próprio NIR → XIR → Quasar permanece restrito e opt-in.

GPU integrada, quatro filas e proteção pelo heap DMA seguro Samsung foram
validados no SM-S926B. Todos os 16 BCn são exportados; BC4–BC7 por computação.
Matrizes cooperativas usam ALU de subgrupo, sem alegação de WMMA nativa.

[Build](BUILDING.md) · [Estado](../docs/current-status.md) · [Scripts](scripts/README.md)
· [Testes](tests/README.md) · [Ferramentas](tools/README.md)
· [Integração e histórico](radv-integration/README.md).

Mapas MGFX2, estado inicial 940, licenças e proveniência continuam preservados.
O perfil MAGELLAN isolado e as séries anteriores não são substituídos em silêncio.
