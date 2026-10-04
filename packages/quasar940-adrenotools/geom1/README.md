# v0.2.5-geom1 — pacote de teste de geometria

**Histórico:** substituído pelo [geom2](../geom2/README.md), que corrige os
dois casos restantes por alinhamento LDS. Os números abaixo pertencem ao geom1.

`AMD_RADV_Quasar_v0.2.5_geom1.zip`: `meta.json` + `vulkan.quasar.so` na raiz.
**Jogos NOT TESTED** nesta build. Não substitui a evidência do visual5 no Cuphead.

Composição: Mesa `e1f3f372c4a661cd0e71a0cdafc4d469d56ecf35`, série 0001–0022,
propostas 0023/0024 (visual5), depois
[0025](../../../quasar/radv-integration/mesa-26.3-devel/geometry-ngg-only-20261004/README.md).
Sem addons diag6/visual1–4. Não modifica o launcher nem a camada BCn instalada.

- SM-S926B: DXVK/P7.2 9/9; geometria 8/10; 220/220 iguais ao Quasar 0019.
- OPEN: dois streams em wave32 (dados e query0) e tess+GS instanciado grande.
- `RADV_XCLIPSE_GE_WAVE64=1` é diagnóstico, não fallback seguro: pode restaurar
  o hang de GS com rasterização. Default geom1: wave32 de geometria.
- FPS/jogos, mesh/task, DX12/Vulkan gerais e CTS não validados por esta entrega.

Próxima validação: jogos com GS/tessellation e DXVK 1.10.x, além de rechecagem
do Cuphead/GTA, comparando geom1 e visual5 sem misturar configurações.

[Evidência](../../../data/devices/SM-S926B/2026-10-04-geometry-0025-15/RESULTS.md) ·
[replay 25 patches/108 arquivos](../../../data/devices/SM-S926B/2026-10-04-geometry-0025-15/replay-geom1.json) ·
[build](../../../quasar/BUILDING.md).
ZIP/SO ficam nos outputs locais; somente metadados, fontes, logs revisados e
instruções entram no Git. Existência no telefone não equivale a teste em jogo.
