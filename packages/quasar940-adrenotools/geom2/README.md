# v0.2.5-geom2 — fechamento das sondas do 0025

`AMD_RADV_Quasar_v0.2.5_geom2.zip`: `meta.json` + `vulkan.quasar.so` na raiz.
Mesa `e1f3f372`, 0001–0022 + 0023/0024 + 0025 revisado; sem addons de diagnóstico.

- Geometria **10/10**, sondas DXVK **9/9**, regressão **220/220 contra Quasar 0019**.
- `gs_streams`, `tess_gs_amp` e `gs_render`: 20 repetições cada, sem novos erros GPU.
- Dois streams e tess+GS grande corrigidos mantendo wave32: base LDS alinhada a 8 bytes.
- Vulkan **1.4.363** confirmado no ICD direto e no Wrapper do Ludashi, com/sem camada BCn.
- **227 extensões não confirmado:** ICD 223; Wrapper 209. O Wrapper filtra/adiciona
  extensões; não houve inflação da lista nem alteração do launcher.
- Jogos/FPS no S926B nesta sessão, mesh/task, DX12/Vulkan geral e CTS **NOT TESTED**.
- RDR2 em outro aparelho, Vulkan: **FAIL relatado** em geom1 e geom2; geom2
  durou mais até `ERR_GFX_STATE`, causa **OPEN**, ainda sem log causal.
- `RADV_XCLIPSE_GE_WAVE64=1` continua diagnóstico, não fallback seguro para jogos.

[Resultados e hashes](../../../data/devices/SM-S926B/2026-10-04-geometry-0025-closure-16/RESULTS.md) ·
[0025](../../../quasar/radv-integration/mesa-26.3-devel/geometry-ngg-only-20261004/README.md) ·
[build](../../../quasar/BUILDING.md) ·
[revisão estática RDR2/Vulkan](../../../docs/investigations/rdr2-vulkan/README.md).

ZIP e SO são outputs locais; somente metadados, código e evidência revisada entram no Git.
Não confundir o geom1 histórico (8/10) com esta revisão.
