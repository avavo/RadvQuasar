# Quasar v0.3.1 — revisão dos resíduos

Pacote local para Xclipse 940 / SM-S926B. A [auditoria revisada](../../../docs/reports/audits/jimvulkan-residual-review-20261014/README.md) corrige a classificação anterior de código de compatibilidade como se fosse apenas ABI/dados.

**Enviado ao celular em 14/10, 21:23 (Brasília):** `Download/Quasar-v0.3.1-residual-AdrenoTools.zip`, com SHA-256 conferido no PC e no SM-S926B. A seleção do driver no launcher não foi alterada. [Registro da entrega](../../../docs/history/quasar-v031-delivery-20261014.md) · [Comprovante público](public/device-delivery.json).

- ZIP AdrenoTools local: `Quasar-v0.3.1-residual-AdrenoTools.zip` (PC e Download do celular; fora do Git).
- Arquivo local de fonte/evidências: `Quasar-v0.3.1-residual-source-evidence.zip` (fora do Git). Os fontes próprios e perfis estão neste repositório.
- [Hashes e escopo](public/package-validation.json)

Foram reimplementados oito grupos de política em nove fontes Mesa. Restam 206 linhas coincidentes em contexto, incluindo 117 classificadas conservadoramente como código executável de compatibilidade. Não se afirma zero código herdado nem autoria exclusiva sobre as regras do hardware.

A biblioteca passou em 20 cenários raster, 26 BC, 15 controles, nove comparações MSAA e quatro ASTC, com contadores de falha da GPU estáveis. Dois modos MSAA 8× ficaram SKIP nas duas builds. Jogos, CTS, scanout físico e desempenho não certificados.

O driver selecionado no launcher não foi alterado. A v0.3.0 e suas evidências permanecem preservadas. O ZIP contém meta.json, vulkan.quasar.so e avisos de terceiros.
