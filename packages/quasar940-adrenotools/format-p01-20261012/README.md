# Quasar P0/P1 RGB8 — MAGELLAN 940

Candidato de 12/10/2026 sobre a revisão r9. [Fonte reproduzível](../../../quasar/radv-integration/magellan-940/README.md), [relatório](../../../docs/investigations/format-p01-20261012.md) e [hashes](artifact.json).

Corrige flags de cópia indireta e host image copy privado de cor. Acrescenta fallback RGB8 UNORM → backing RGBA8 com alpha um, swizzle e transferências de três bytes preservados. Default ligado; `RADV_XCLIPSE_RGB8=0` desliga. Limite: imagens 2D optimal, uma amostra, flags de criação zero, sampled/transfer/host. Sem storage, attachment, blit, mutable/sparse, RGB sRGB/BGR ou imagens externas/AHB.

No SM-S926B 12 GB: RGB8 46 PASS e P0 37 PASS tanto no ICD quanto no Wrapper; auditoria 252 consultas/117 criações PASS. Contadores GPU zero/estáveis. Não é certificação CTS; jogos, desempenho e regressões gerais seguem pendentes. O pacote foi preparado localmente, sem selecionar o driver no launcher.

Com Wrapper que emula BCn, continuar `DISABLE_BCN_COMPUTE=1 WRAPPER_EMULATE_BCN=0`; o wrapper maior deste laboratório também exige `WRAPPER_ASTC_8x8=0`. Não precisa forçar RGB8=1. Correções de materiais do RE2 não são atribuídas a este candidato.

ZIP `RADV_Quasar_v0.2.6_format_p01_MAGELLAN.zip`: somente `meta.json` e `vulkan.quasar.so` na raiz. [Resultados](../../../data/devices/SM-S926B/2026-10-12-format-p01/RESULTS.md). Pacotes históricos preservados.
