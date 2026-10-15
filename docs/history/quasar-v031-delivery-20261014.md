# Quasar v0.3.1 — entrega ao celular em 14/10/2026

O pacote `Quasar-v0.3.1-residual-AdrenoTools.zip` foi transferido por ADB para `Download/` do SM-S926B em **14/10/2026 às 21:23, horário de Brasília** (15/10/2026 00:23 UTC). O SHA-256 lido no celular coincidiu com o do PC. A transferência não instalou o pacote nem alterou o driver selecionado no launcher.

| Artefato | Identidade |
|---|---|
| ZIP AdrenoTools | 4.179.482 bytes |
| SHA-256 do ZIP, PC e celular | `299f3e7dfb4775a96b46b0638ab04f262eda75c2ad54f68af0d3532784583ac0` |
| Biblioteca `vulkan.quasar.so` | 17.744.128 bytes |
| SHA-256 da biblioteca | `e67f2229657e7dc85255dae812b67ea33b932d2402351bf9d5512a4e4ec004be` |
| Perfil de fonte | `dc4c3f6ca4f728869bd808659cd87184cfc29f10eaa80842d70aeabb14aa979d` |
| Base Mesa | `e1f3f372c4a661cd0e71a0cdafc4d469d56ecf35`, 26.3.0-devel |

O ZIP foi conferido antes do envio: `meta.json`, `vulkan.quasar.so` e `THIRD_PARTY_NOTICES.txt`, com a biblioteca correspondente ao manifest testado. [Comprovante público da transferência](../../packages/quasar940-adrenotools/quasar4-owned-residual-20261014/public/device-delivery.json) e [manifest da publicação](../../packages/quasar940-adrenotools/quasar4-owned-residual-20261014/public/publication.json) preservam os hashes dos registros originais locais.

## Escopo da versão

A [revisão dos resíduos](../../reports/audits/jimvulkan-residual-review-20261014/README.md) registra oito grupos de política reimplementados em nove fontes Mesa nesta última etapa, dentro de uma série de 36 patches. Permanecem 206 linhas coincidentes em contexto, incluindo 117 de código executável de compatibilidade; isso não certifica ausência de código do Jim ou autoria exclusiva.

O mesmo binário foi validado anteriormente no SM-S926B em 20 cenários raster, 26 BC, 15 controles nativos, nove pares MSAA e quatro pares ASTC. Dois modos MSAA 8× ficaram SKIP nas duas versões comparadas. Contadores de falha da GPU permaneceram estáveis. [Validação pública](../../reports/audits/jimvulkan-residual-review-20261014/public/validation.json). Jogos, CTS, scanout físico e ganho de FPS não foram certificados.

Esta publicação inclui fonte própria, perfis/patches, ferramentas, auditorias e derivadas públicas revisadas. ZIPs, bibliotecas reconstruídas, readbacks binários, logs brutos e identificadores do aparelho continuam locais. As derivadas identificam explicitamente os hashes dos originais; não devem ser usadas como se fossem os arquivos brutos exigidos pelos verificadores locais.

## Próxima sessão

O [plano de 15/10](../plans/2026-10-15-jim-bcn-mesa.md) registra a preferência nova: usar a implementação BCn do Jim como referência principal, integrar as diferenças relevantes, manter a fonte Mesa diretamente no repositório e atualizar a base. Esses trabalhos não foram aplicados à v0.3.1 enviada. A [auditoria dos 11 commits](../../reports/audits/jimvulkan-11-commits-20261014/README.md) é o ponto de partida.
