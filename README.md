# Quasar — Xclipse 940 / MAGELLAN

Driver Vulkan experimental para Samsung Xclipse 940 / Exynos 2400. Graphics
e os caminhos gerais de compute usam RADV/NIR/ACO sobre Mesa 26.3.0-devel.
O backend próprio Quasar continua restrito e opt-in.

Versão atual: [Quasar v0.4.1 — BCn exato próprio](packages/quasar940-adrenotools/quasar4-own-bcn-20261015/README.md). A fonte principal está em [`mesa/`](mesa/), base `3c51dc0c` (26.3.0-devel). Kernels e controlador exatos BC4/BC5/BC6H/BC7 usam a implementação Quasar; tabelas Mesa/Intel e outras contribuições JimVulkan permanecem creditadas. Passaram 151 controles nativos e 40 pares de materiais. Carriers com perdas ficam opt-in. [Build sem checkout externo](quasar/radv-integration/vendored-mesa-own-bptc-20261015/README.md) · [Runtimes e limites](docs/investigations/own-bcn-runtime-20261015.md) · [Estado vigente](docs/current-status.md).

As versões descritas a seguir são históricas; as contagens de coincidências e as validações delas não descrevem a nova integração BCn.

Versão local mais recente: [Quasar 4 — revisão dos resíduos](quasar/radv-integration/magellan-quasar4-own-residual/README.md), v0.3.1. A [segunda auditoria](reports/audits/jimvulkan-residual-review-20261014/README.md) corrige a classificação anterior: foram reimplementados oito grupos de política em nove fontes; restam 206 linhas coincidentes, incluindo código executável de compatibilidade. A biblioteca passou em 20 cenários raster, 26 BC, 15 controles, nove pares MSAA e quatro ASTC. Dois modos MSAA 8× ficaram SKIP; jogos e CTS não testados. [Pacote local](packages/quasar940-adrenotools/quasar4-owned-residual-20261014/README.md).

A v0.3.0 e sua revisão inicial permanecem preservadas como histórico.

**Entrega ao celular:** ZIP v0.3.1 no Download do SM-S926B, enviado em 14/10 às 21:23 (Brasília), com hash conferido e seleção do launcher preservada. [Registro](docs/history/quasar-v031-delivery-20261014.md) · [Plano da próxima sessão](docs/plans/2026-10-15-jim-bcn-mesa.md).

A entrega v0.2.9 de diagnósticos próprios e suas evidências anteriores permanecem preservadas.

Limpeza anterior: [Quasar 4 Minimal](quasar/radv-integration/magellan-quasar4-minimal/README.md), v0.2.8, com driver 869.056 bytes menor que o Paridade e backing de diagnóstico BC de 4 KiB quando desligado. Seu pacote e suas evidências permanecem preservados.

## Entrega Paridade anterior — 14/10/2026

O perfil entregue é [Quasar 4 Paridade](quasar/radv-integration/magellan-quasar4-parity/README.md),
versão v0.2.7. O ZIP foi copiado para o Download do SM-S926B e o SHA-256 foi
conferido; essa entrega não alterou a seleção/instalação do driver.

- GPU classificada como integrada (`device_type=1`), uma família de quatro filas (`flags=31`).
- Memória protegida e `pipelineProtectedAccess` pelo heap seguro Samsung de 64 MiB.
- As 13 extensões ausentes na união dos relatórios RADV/stock foram incorporadas com implementação e testes delimitados.
- Os 16 formatos BC1–BC7 são exportados. BC1–BC3 permanecem nativos; BC4–BC7 usam decodificação por computação na GPU.

O suporte nativo BC4 no silício permanece inconclusivo: o teste externo de
bloco constante com endpoints `80/80` foi invalidado como prova do codec.
BC4–BC7 não anunciam filtragem min/max. ASTC continua opt-in neste perfil.

[Validação final](data/devices/SM-S926B/2026-10-14-parity-final/public/validation.json):
33 registros PASS, oito pares BC1–BC3 idênticos ao Samsung e dois controles
min/max SKIP. A [revisão anterior de 232 pares](docs/investigations/bc123-review-20261014.md)
corresponde a outro hash; não é a bateria completa do ZIP entregue.
Não há resultado de jogos/CTS ou ganho de FPS demonstrado nesta entrega.

| Área | Entrada |
| --- | --- |
| Estado e pendências | [Estado vigente](docs/current-status.md) |
| Implementação, defaults e limites | [Perfil Paridade](quasar/radv-integration/magellan-quasar4-parity/README.md) |
| Build e reprodução | [Build Android](quasar/BUILDING.md) |
| Evidência BC1–BC3 | [Revisão nativa](docs/investigations/bc123-review-20261014.md) |
| Entregas e hashes | [Pacotes](packages/README.md) |
| Evolução e resultados negativos | [Registro da entrega](docs/history/quasar4-parity-20261014.md) |
| Estrutura e publicação | [Mapa](docs/repository-layout.md), [CONTRIBUTING](CONTRIBUTING.md) |

As versões anteriores, patches e resultados datados são preservados para
reprodução e bisseção. Texturas de jogos, dumps privados, identificadores do
aparelho e arquivos de build ficam locais. As evidências públicas são
derivadas separadamente, com hashes dos originais e sanitização documentada.
