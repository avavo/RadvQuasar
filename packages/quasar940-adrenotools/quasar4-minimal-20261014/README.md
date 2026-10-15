# Quasar v0.2.8 Minimal — candidato

Registro histórico da etapa anterior à conexão ADB. O mesmo binário foi validado depois no SM-S926B e ganhou um [pacote final com evidência GPU](../quasar4-minimal-gpu-20261014/README.md). Os metadados e os ZIPs deste candidato preservam seu estado original.

ZIP local: AdrenoTools (`Quasar-v0.2.8-minimal-candidate-AdrenoTools.zip`, artefato local fora do Git). Fonte e evidências: arquivo de reprodução (`Quasar-v0.2.8-minimal-source-evidence.zip`, artefato local fora do Git).

Driver: `4fbedd91977ab98eda689012785e8b84940800f7239ba2e9f111592477352f40`, 17.602.432 bytes. É 869.056 bytes menor que o Paridade, redução de 4,705%. O ZIP contém `meta.json` e `vulkan.quasar.so` na raiz, com CRC conferido.

Build Android, replay de 24 patches, controles host de alocação/concorrência e comparação dos quatro shaders mantidos passaram. **GPU, jogos e CTS pendentes:** não havia SM-S926B conectado por ADB. O pacote está marcado como candidato e não foi instalado ou selecionado no telefone.

[Implementação e reprodução](../../../quasar/radv-integration/magellan-quasar4-minimal/README.md) · [Metadados e hashes dos ZIPs](public/package.json).
