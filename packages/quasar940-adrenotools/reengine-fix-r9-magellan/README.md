# reengine fix r9 MAGELLAN

Candidato de 11/10/2026, Quasar v0.2.6. Somente Xclipse 940/MAGELLAN. [Fonte consolidado](../../../quasar/radv-integration/magellan-940/README.md) e [validação](../../../docs/investigations/magellan-review-20261011.md).

Acrescenta gate ACO de três compiladores na classe de 8 GB/quatro acima, budget físico compartilhado com reserva e profiling CPU opt-in. Cache persistente mantido. Suporte exclusivo a outras Xclipses/Titan retirado; mapa/ctxinit da 940 e licenças compartilhadas preservados.

BC1–BC3 nativos, BC4 exato, BC5 UNORM/BC7 2D ASTC 4×4; signed/BC6H em fallback preservando HDR. Não muda APK, wrapper, camada BCn, FEX, controles nem gráficos. DriverID Samsung é automático sob Wrapper; BC7 ASTC já é default.

No Wrapper com emulação BCn, manter apenas `DISABLE_BCN_COMPUTE=1 WRAPPER_EMULATE_BCN=0`; o wrapper maior fornecido pelo usuário exige também `WRAPPER_ASTC_8x8=0`. Controles de compile/budget/profiling são opcionais.

Build/replay 121 arquivos, 58 controles finais, oracle ASTC 38 casos, requisitos 408, teste concorrente Android e budget host PASS. 90 controles de máscaras/arrays reais passaram na build inicial funcionalmente igual. Ganho de FPS/RAM e materiais do RE2 na partida **pendentes**; r8 permanece selecionada durante a revisão. Sombras, materiais molhados/plantas e assertion do amigo continuam abertos.

ZIP: `RADV_Quasar_v0.2.6_reengine_fix_r9_MAGELLAN.zip`, com somente `meta.json` e `vulkan.quasar.so` na raiz. Hashes em [artifact.json](artifact.json). Não substituir ZIPs históricos.
