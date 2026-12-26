# Quasar v0.3.0 — substituições auditadas

Pacote local para Xclipse 940 / SM-S926B. [Auditoria dos 66 arquivos](../../../docs/reports/audits/jimvulkan-replacement-20261014/README.md).

- ZIP AdrenoTools (`Quasar-v0.3.0-owned-AdrenoTools.zip`, artefato local fora do Git)
- Fonte alterado, patches e evidências (`Quasar-v0.3.0-owned-source-evidence.zip`, artefato local fora do Git)
- [Hashes e escopo](public/package-validation.json)

47 arquivos tiveram implementações/módulos substituídos; 19 preservam upstream, interfaces ou regras/workarounds do hardware. Ainda há 271 linhas coincidentes em contexto, listadas na auditoria. Não se afirma código 100% exclusivo do Quasar.

A mesma biblioteca passou no SM-S926B em 20 cenários raster, 26 BC, 15 controles nativos e quatro comparações ASTC, sem mudança nos contadores de falha da GPU. Jogos, CTS, scanout físico e ganho de desempenho não foram certificados.

A versão selecionada/instalada no launcher não foi alterada. O pacote anterior permanece preservado. O ZIP contém meta.json, vulkan.quasar.so e os avisos de terceiros; o arquivo de fonte/evidências acompanha as atribuições e a base Mesa necessária para reprodução.
