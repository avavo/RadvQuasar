# Substituição dos diagnósticos — 14/10/2026

Seis módulos antigos foram excluídos e substituídos pelo [módulo próprio do Quasar](../../../../quasar/src/quasar_diagnostics.c), com estado por thread, configuração sincronizada e relógios separados para CPU e tempo decorrido. Também saiu o contador de CPU embutido no decoder BC. As chamadas usam a implementação nova; os símbolos antigos estão ausentes do ELF.

Driver: `92d6931ae19213cbbda8fa12a335c4f60ccdcab016223452b55eea2b0f940167`, **17.600.128 bytes**. Redução adicional de **2.304 bytes** frente ao Minimal. Não foi medido ganho de FPS.

- [Fonte, símbolos, shaders e recursos BC](public/replacement-validation.json).
- [Replay dos 25 patches](public/source-replay.json).
- [Nove cenários host, 64 threads e 128.000 eventos](public/host-validation.json).
- [GPU: 53 controles PASS e comparações de pixels](public/gpu/validation.json).
- [Manifest dos registros exportados](public/gpu/publication.json).
- [Perfil e configurações](../../../../quasar/radv-integration/magellan-quasar4-own-diag/README.md).

Os oito pares BC1–BC3 coincidiram com Samsung. Os oito pares com a opção ASTC coincidiram com o Minimal; seis usam ASTC e dois são controles BC4/UNORM8. ASTC já é uma transcodificação com perdas, e essa comparação verifica preservação do comportamento anterior. Os dois SKIP min/max são capacidades não anunciadas.

O teste Android confirmou relógios separados e 64 relatórios sem mistura entre threads. Os contadores de erro da GPU começaram e terminaram em `GHG_S=1`, `GPF_S=1`, outros quatro zero. Os resultados host/fonte têm `gpu_tested=false` por escopo; a evidência integrada registra `gpu_tested=true` para este hash.

Esta etapa substitui diagnóstico/profiling. Mapa MGFX2, decoders BC e passes NIR continuam no perfil com seus avisos de autoria. Jogos, CTS, FPS, RAM total e scanout físico não foram avaliados.
