# Quasar v0.2.8 Minimal — controles nativos PASS

ZIP AdrenoTools (`Quasar-v0.2.8-minimal-AdrenoTools.zip`, artefato local fora do Git) · Fonte e evidências (`Quasar-v0.2.8-minimal-source-evidence.zip`, artefato local fora do Git) · [Manifest do pacote](public/package.json).

Driver: **17.602.432 bytes**, SHA-256 `4fbedd91977ab98eda689012785e8b84940800f7239ba2e9f111592477352f40`. Redução de **869.056 bytes / 4,705%** frente ao Paridade. O ZIP tem somente `meta.json` e `vulkan.quasar.so` na raiz; o CRC e os bytes da biblioteca foram conferidos. A versão continua experimental e esta entrega é local.

Build Android arm64/API 34, replay de 24 patches e controles host passaram. No SM-S926B, o binário exato passou 49 controles nativos, oito comparações BC1–BC3 byte-idênticas ao Samsung e oito comparações com a opção ASTC byte-idênticas ao Paridade. Seis pares exercitam o shader ASTC; dois são controles BC4/UNORM8. Os dois SKIP de min/max correspondem a capacidades não anunciadas. Os contadores de erro permaneceram iguais ao início da rodada. [Validação GPU e hashes da evidência](../../../docs/reports/audits/jimvulkan-cleanup-20261014/public/gpu/validation.json).

Foram retirados os carriers antigos sem roteamento, a LUT EAC, sete helpers sem chamadas e estado de cache sem consumidor. O backing solicitado para diagnóstico BC desligado passou de 260 KiB para 4 KiB; o completo é criado sob demanda. As adaptações necessárias à Xclipse 940 e os quatro shaders ativos foram preservados. [Detalhes da limpeza](../../../quasar/radv-integration/magellan-quasar4-minimal/README.md).

O fonte testado e o perfil final diferem somente nos metadados de validação. O empacotador confere essa relação, os hashes de fonte/patches, os registros e os readbacks. O arquivo de reprodução inclui ambos os perfis, a série, os inputs modificados, scripts e evidências.

Jogos, CTS, FPS, RAM total de jogos e scanout físico não foram avaliados nesta rodada. A comparação ASTC confirma preservação do comportamento da transcodificação com perdas; não comprova equivalência ao formato original.
