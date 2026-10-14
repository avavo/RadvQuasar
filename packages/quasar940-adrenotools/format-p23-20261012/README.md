# Quasar P2/P3 — MAGELLAN 940

Candidato de 12/10/2026 sobre P0/P1. [Relatório](../../../docs/investigations/format-p23-20261012.md), [fonte](../../../quasar/radv-integration/magellan-940/README.md) e [hashes](artifact.json).

P010 AHB com acesso CPU e layout Samsung reconhecido: importação/conversão nearest validada até 1920×1080. Layouts externos desconhecidos e P010 GPU-only são recusados. Filtragem linear retirada de R10X6/R12X4 e YCbCr 420 de dois planos de 10/12 bits após erros reais; nearest/transfer mantidos.

P0/P1 foi revalidado: RGB8 46/P0 37 PASS no ICD e Wrapper. P2: 66 controles privados, 20 AHB por tamanho. P3: 176 mips RGBA de PVRTC1 convertido passaram. **PVRTC permanece sem suporte anunciado no driver**; a conversão é uma ferramenta separada, sem PVRTC2.

ZIP do driver: `RADV_Quasar_v0.2.6_format_p23_MAGELLAN.zip`, somente `meta.json` e `vulkan.quasar.so` na raiz. Ferramentas arm64: `Quasar_format_p23_tools_arm64.zip`, com decoder, probe, shaders, runner e licença. Não selecionado no launcher. CTS, jogos e regressões gerais continuam pendentes.

Wrapper BCn: `DISABLE_BCN_COMPUTE=1 WRAPPER_EMULATE_BCN=0`; o wrapper maior do laboratório exige também `WRAPPER_ASTC_8x8=0`. Os resultados desta rodada não demonstram correção dos materiais do RE2.
