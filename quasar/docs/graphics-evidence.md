# Graphics — resumo das provas e limites

Entrega de 14/10: [validação Paridade](../../data/devices/SM-S926B/2026-10-14-parity-final/README.md), com layouts unificados, apresentação e BCn. [Revisão nativa BC1–BC3](../../docs/investigations/bc123-review-20261014.md): 232 pares históricos, oito adicionais no binário entregue. Jogos/CTS não foram revalidados. As matrizes anteriores permanecem delimitadas pelos seus hashes.

Atualizado em 2026-10-04. Este é o índice de continuidade gráfica.
As 1.926 linhas de rodadas anteriores estão preservadas no
[histórico integral](../../archive/documentation/module/graphics-evidence-through-2026-10-02.md).
Estado vigente do projeto em [current-status](../../docs/current-status.md).

## Caminho e base

Graphics usa RADV → NIR → **ACO** sobre Mesa `26.3.0-devel` / `e1f3f372`.
O backend próprio Quasar é um subconjunto de compute opt-in; não declarar
que os jogos usam o encoder XIR por renderizarem nesse ICD.
[Série consolidada 0001–0022](../radv-integration/mesa-26.3-devel/README.md).

## Provas registradas

| Área | Resultado / evidência |
| --- | --- |
| Primeiro triângulo e variabilidade | Bloco Samsung CVC inicializado; história e A/B no [register layout](register-layout-audit-20260927.md) |
| Level 1 | 57 cenas; 210/220 comparações byte-idênticas ao stock, diferenças classificadas [S721B](../../data/devices/SM-S721B/2026-09-28-p70-level1/RESULTS.md) e [S926B](../../data/devices/SM-S926B/2026-10-01-p71b-confirm-01/RESULTS.md) |
| Level 2 | Renderização/apresentação via Wrapper no escopo dos [testes S721B](../../data/devices/SM-S721B/2026-09-29-level2-gamenative/RESULTS.md), não WSI Android direto/CTS |
| Memória/imports | [0017](../../data/devices/SM-S926B/2026-10-01-p71f-memory-fix-01/RESULTS.md), [0018](../../data/devices/SM-S926B/2026-10-01-gta-import-va32-03/RESULTS.md), [pool0019](../../data/devices/SM-S926B/2026-10-01-cuphead-pool-06/RESULTS.md) |
| Compute image/texel wave32 | Fix VOPD0020: [casos nativos padrão e wave64](../../data/devices/SM-S926B/2026-10-02-vopd-fix-09/RESULTS.md) |
| ACO delay capability | [0021](../../data/devices/SM-S926B/2026-10-02-visual-delay-10/RESULTS.md), sem alegação de fix do Cuphead |
| Vertex input/prolog/GPL | [0022 causal A/B](../../data/devices/SM-S926B/2026-10-02-vertex-prolog-11/RESULTS.md), seis casos 1/512 draws |
| NGG/XFB/GS/tessellation/DrawAuto/queries | [0025 revisado / geom2](../../data/devices/SM-S926B/2026-10-04-geometry-0025-closure-16/RESULTS.md): DXVK 9/9, geometria 10/10, 220/220 contra Quasar 0019; jogos locais NOT TESTED nesta rodada |
| API / extensões | Vulkan 1.4.363 no ICD e Wrapper; requisito 227 OPEN: 223 ICD / 209 Wrapper, não validação CTS |
| Regressão recente | 220/220 entre ICDs Quasar; ABI9/3/0, P6 35/2/0, AHB/memória preservados nos respectivos controles |

220/220 **não** significa igualdade com Samsung; a comparação contra stock
é 210/220. Testes de subconjunto não validam todo formato, estado dinâmico,
WSI, shader ou combinação de features.

## Jogos: fronteira atual

Cuphead0022 puro falhou com DEVICE_LOST e corrupção. Diag6 contornou o ponto
de travamento na janela registrada, com timing/serialização alterados:
[evidência](../../data/devices/SM-S926B/2026-10-02-gpu-report-12/RESULTS.md).
O workaround 0023 foi validado pelo colaborador em GTA SA/S721B e, no pacote visual5,
em 6 min de Cuphead/S926B sem DEVICE_LOST, sem precisar do diag6.

**0.2.3 visual do Cuphead: resolvido no driver.** A corrupção não vinha da renderização
do RADV. A camada BCn e o Wrapper dos launchers emulavam BC1–BC3 por causa do driverID, e
a camada antiga ignorava o upload `vkCmdCopyBufferToImage2` do DXVK 2.x. Com o 0024 (ID
Samsung sob o Wrapper), BC1–BC3 seguem nativos e o readback é bit a bit idêntico ao stock.
[Investigação](../../docs/investigations/cuphead-0.2.3/README.md) ·
[resultados](../../data/devices/SM-S926B/2026-10-03-cuphead-bcn-layer-14/RESULTS.md).

## Limites conhecidos

- Transform feedback antes FAIL no visual5; XFB/resume e GS/TES com um
  stream agora PASS nos casos do 0025, não suporte irrestrito.
- GS com dois streams e tess+GS instanciado grande corrigidos no geom2,
  com alinhamento LDS de 8 bytes e 20/20 repetições por caso. Demais combinações/mesh/task sem
  aprovação. Wave64 é A/B que pode reintroduzir hang de GS, não fallback seguro.
- Constantes/encoder próprios de compute têm matriz e gate específicos;
  suas provas não transferem automaticamente para shaders gráficos gerais.
- Probes nativos simples de layout/AHB passaram sem reproduzir o artefato;
  isso não valida o conteúdo/recurso usado pelo Cuphead.
- Estabilidade geral, desempenho de produção e CTS não concluídos.
- Cuphead/GTA no visual5 não validam o geom2: jogos locais do 0025 NOT TESTED nesta rodada.
- RDR2/Vulkan: FAIL externo em geom1/geom2, causa OPEN. A
  [revisão estática GFX](../../docs/investigations/rdr2-vulkan/README.md) não é execução GPU.

[Compatibilidade](dxvk-compatibility.md), [build](../BUILDING.md),
[registro físico do 940](register-layout-audit-20260927.md).
