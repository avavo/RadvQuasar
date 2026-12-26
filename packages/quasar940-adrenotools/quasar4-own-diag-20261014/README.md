# Quasar v0.2.9 — diagnósticos próprios

ZIP AdrenoTools (`Quasar-v0.2.9-own-diag-AdrenoTools.zip`, artefato local fora do Git) · Fonte e evidências (`Quasar-v0.2.9-own-diag-source-evidence.zip`, artefato local fora do Git) · [Manifest do pacote](public/package.json).

Os seis módulos antigos de logs/profiling foram excluídos e substituídos pelo módulo próprio `quasar_diagnostics.c/.h`. Os símbolos antigos estão ausentes do binário. A implementação usa estado por thread, CPU e tempo decorrido separados, controles `QUASAR_*` e compatibilidade com as configurações anteriores.

Driver: **17.600.128 bytes**, SHA-256 `92d6931ae19213cbbda8fa12a335c4f60ccdcab016223452b55eea2b0f940167`. São **2.304 bytes a menos** que o Minimal. O ZIP contém somente `meta.json` e `vulkan.quasar.so` na raiz, com os bytes e o CRC conferidos. Esta entrega é local e continua experimental.

Build Android e replay dos 25 patches passaram. Nove cenários host exercitaram 64 threads e 128.000 eventos no laço concorrente. No SM-S926B passaram **53 controles nativos**, oito comparações BC1–BC3 byte-idênticas ao Samsung e oito comparações com a opção ASTC byte-idênticas ao Minimal. O teste nativo de relógios/threads também passou. Os contadores de erro da GPU permaneceram iguais ao início da rodada.

O perfil original do teste e o perfil final diferem somente em `device_validation`. O empacotador confere essa relação, os hashes do fonte e os registros/readbacks. O arquivo de reprodução inclui os dois perfis, o módulo Quasar, a série, os inputs modificados e a evidência.

[Detalhes e configurações](../../../quasar/radv-integration/magellan-quasar4-own-diag/README.md) · [Auditoria da substituição](../../../docs/reports/audits/quasar-owned-diagnostics-20261014/README.md).

Esta etapa substitui diagnóstico/profiling. Mapa MGFX2, decoders BC e passes NIR continuam com seus avisos de autoria. Jogos, CTS, FPS, RAM total e scanout físico não foram avaliados nesta rodada.
