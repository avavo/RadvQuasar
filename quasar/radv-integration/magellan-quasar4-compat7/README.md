# Quasar 4 Compat 7 — primeiro lote de opcionais

Acrescenta dois estados dinâmicos ao Xclipse 940, sobre a Compat 6 R2. Ambos permanecem dentro dos limites já expostos pelo driver. Não acrescenta seleção de streams diferentes de zero, expansão adicional de cobertura ou novos nomes de extensão. O Vulkan nativo continua em 1.4.363; as sondas solicitam 1.3 para permitir controles na base anterior/stock.

| Feature em `VK_EXT_extended_dynamic_state3` | Implementação | Limite preservado |
|---|---|---|
| `extendedDynamicState3RasterizationStream` | Comando, máscara dinâmica, estado de pipeline, cópia/restauração e rastreamento em command buffers. | Somente stream 0; `transformFeedbackRasterizationStreamSelect=false`. |
| `extendedDynamicState3ExtraPrimitiveOverestimationSize` | Comando, máscara dinâmica, estado de pipeline, cópia/restauração e rastreamento em command buffers. | Somente extra 0; máximo e granularidade 0. A cobertura conservativa fixa continua disponível. |

O backend já executava esses valores nos pipelines estáticos. A mudança permite expressá-los como estados dinâmicos. Valores fora do limite não são anunciados. A especificação exige stream 0 quando a seleção de stream não é suportada e permite máximo de sobre-estimação extra igual a zero: [vkCmdSetRasterizationStreamEXT](https://docs.vulkan.org/refpages/latest/refpages/source/vkCmdSetRasterizationStreamEXT.html), [limites Vulkan](https://docs.vulkan.org/spec/latest/chapters/limits.html). Isso é suporte limitado da API, sem aumento da capacidade física da GPU.

## Evidência desta biblioteca

SO SHA256: `8065addcdd0fd3df1f4c19da4fff1bb8b1cdfe37958f7ec9961597c0cac35fd4`.

- 24 casos na GPU: geometry shader com emissão explícita no stream 0; pipelines estáticos, cada estado dinâmico separado e ambos; command buffers primários e secundários; rasterização normal, conservativa overestimate e underestimate. Imagens e guardas coincidiram com os controles estáticos. Os três controles também coincidiram com a Compat 6 R2.
- Consulta Vulkan confirmou os dois bits ativos e limites zero. Mantidos `meshShader=true` e `taskShader=false`.
- Regressão nesta biblioteca: 45 casos de mesh, 74 verificações RGB e 40 rodadas de contagem/cópia de oclusão aprovados.
- Contadores GHG_S/GTO_S permaneceram em 2 nos testes desta build. O valor vem dos experimentos rejeitados da revisão anterior; não foi uma sessão inteira sem falhas.

Registros: `data/devices/SM-S926B/2026-10-13-compat7-device/validation.json`. Os testes direcionados não são certificação Vulkan nem de jogos. PVRTC, host copies e Android release herdaram a implementação e as evidências da R2; não foram todos repetidos nesta revisão.

## Pendências

Restam 15 features originalmente unsupported: sparse MSAA em 2/4/8/16 amostras, blend avançado dinâmico, W scaling, viewport swizzle, coverage-to-color, coverage modulation/tabelas/reduction, representative fragment test e shading-rate image no modelo NV. `optional-status.json` preserva a lista. Nenhum backend foi implementado para esses caminhos nesta revisão.

Os itens “untested” do relatório original não se tornam “pass” por esta mudança. O Faux pode mostrar os dois novos bits como “untested” caso não tenha uma verificação para eles. A contagem de nomes de extensões não deve aumentar por estes dois bits. As quatro extensões privadas QUASAR mantêm ABI 1.

Continuam pendentes os artefatos coloridos de Pipeline Barriers, as diferenças de filtragem ASTC, a lentidão/frametime comparada ao stock, task/gang no SGPU, apresentação compartilhada pública e ampliação dos casos de mesh. FPS desta biblioteca não foi medido. Nenhuma correção desses problemas é atribuída aos dois opcionais.

## Reprodução e pacote

1. Verificar `prepare-quasar4-compat7.py SOURCE`: replay de 12 patches e 149 arquivos.
2. Compilar com `build-compat6-candidate.py SOURCE BUILD --profile quasar/radv-integration/magellan-quasar4-compat7/profile.json --output quasar/build-compat7-20261013`.
3. Compilar sondas com `build-compat7-probes.py SOURCE`; os shaders e sondas de regressão da Compat 6 também são necessários no laboratório do dispositivo.
4. Executar sondas com `run-compat6-device.py --driver-name vulkan.compat7.so --output data/devices/SM-S926B/2026-10-13-compat7-device ...`. O manifesto separa consulta de capacidade e execução.
5. Executar `summarize-compat7-device.py`, depois `package-compat7-candidate.py SOURCE BUILD`.

ZIP AdrenoTools: `Quasar-v0.2.6-quasar4-compat7-AdrenoTools.zip`, somente `meta.json` e `vulkan.quasar.so` na raiz. SHA256: `479ebfa5f8a582f85ca01aa0f85a0bdd37515fb2353c5f94d3565b0ef6b3f91f`.

Copiado e verificado em Downloads do PC e do celular. Instalado em uma pasta própria e selecionado no contêiner 1 do Winlator, com backup e demais opções preservadas. O Faux permaneceu na R2: selecionar `Quasar 4 Compat 7` no gerenciador de drivers antes de consultar. Não foram substituídos wrappers, DLLs, cache, clocks, swap ou políticas térmicas. A identidade de cache da R2 foi preservada, pois esta mudança não altera formatos internos nem código de shaders.
