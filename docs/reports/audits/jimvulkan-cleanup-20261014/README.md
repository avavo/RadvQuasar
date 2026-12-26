# Limpeza JimVulkan — 14/10/2026

Implementação no [perfil Minimal](../../../../quasar/radv-integration/magellan-quasar4-minimal/README.md), derivada da auditoria de Paridade. Build, replay, testes host e controles nativos no SM-S926B passaram para o novo hash.

Driver: `4fbedd91977ab98eda689012785e8b84940800f7239ba2e9f111592477352f40`, 17.602.432 bytes. Redução: 869.056 bytes (4,705%). Os quatro payloads de shader mantidos são idênticos aos do binário anterior.

- [Verificação do fonte/binário e do escopo](public/cleanup-validation.json).
- [Replay da série de 24 patches](public/source-replay.json).
- [Funções reais: alocação, transições, falhas e concorrência](public/host-validation.json).
- [Hash do registro local: Log dos testes host](public/log-index.json).

- [GPU: 49 controles PASS, oito pares nativos Samsung e oito pares com a opção ASTC](public/gpu/validation.json).
- [Manifest dos registros e readbacks exportados](public/gpu/publication.json).
- [Pacote final local](../../../../packages/quasar940-adrenotools/quasar4-minimal-gpu-20261014/README.md).

Os 49 controles incluem BC4–BC7 com logging ligado/desligado, signed/HDR, mips, arrays, cópia e restauração de estado; inicialização, filas, proteção, matrizes, GPA, layouts unificados e apresentação. Os dois SKIP min/max correspondem a formatos sem essa capacidade anunciada. Seis pares exercitam ASTC; dois verificam que BC4 mantém UNORM8 com a opção ligada. A comparação ASTC mede preservação dos pixels do Paridade, pois a transcodificação já é com perdas. Não se ampliou a tolerância do oráculo CPU.

Os contadores começaram e terminaram com `GHG_S=1`, `GPF_S=1` e os outros quatro em zero; não houve incremento durante os testes. As falhas existentes antes da rodada não são atribuídas ao Minimal. Os registros de preparação superados estão identificados na validação e preservados; não contam como PASS.

As entradas `gpu_tested=false` dos controles host/fonte descrevem o escopo desses controles; a prova integrada é `gpu/validation.json`, com `gpu_tested=true`. O perfil originalmente testado foi preservado. A alteração posterior de metadados muda somente `device_validation`, sem recompilar ou substituir o binário. Jogos, CTS, FPS, RAM total e scanout físico não foram avaliados nesta rodada.
