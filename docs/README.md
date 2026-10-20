# Documentação Quasar

**Estado vigente: [candidato de memória BC7](investigations/bc7-memory-preference-20261020.md), 20/10/2026.**
O conflito das três opções explícitas volta a preferir alias BC3. Dezessete
pares de imagem e controles de memória passam; os fechamentos em jogos
continuam sem causa comprovada. A 0.4.6 r2 permanece a referência de
estabilidade relatada pelo usuário. A revisão de
[extensões](investigations/extension-contract-review-20261020.md) e o
[protótipo BC6H HDR r2](investigations/bc6h-astc-hdr-r2-20261020.md)
registram as pendências que não foram incorporadas ao driver.
[Padrões e variáveis BCn](bcn-configuration.md),
[Miles Morales/memória](investigations/spiderman-mm-memory-20261018.md) e
[revisão do r2](investigations/mm-memory-r2-review-20261019.md).
O [checkpoint R4/RE4](investigations/quasar-045-re4-checkpoint-20261018.md)
preserva o fechamento anterior e a configuração reduzida do RE4.

A [otimização ASTC atual](investigations/astc-optimization-20261019.md) evita
trabalho repetido no BC5 e reaproveita cálculos do BC7. Passam 1.310.720 blocos
BC5 e 65.792 BC7 com saída idêntica. Tempos no host, decoder Arm e SPIR-V
estão documentados; esta rodada foi feita sem ADB e não mede desempenho na GPU.
O [ZIP experimental e TXT](../packages/quasar940-adrenotools/quasar4-astc-opt-20261019/README.md)
foram entregues posteriormente em Downloads do computador, com a mesma biblioteca.

O [protótipo BC6H→ASTC HDR](investigations/bc6h-astc-hdr-prototype-20261019.md)
passa no host e em 3.585 casos de compute no celular. A amostragem HDR nativa
continua sem validação, com os formatos consultados indisponíveis no stock e
Quasar. O protótipo não adiciona variável ativa ou ZIP de driver.

O fonte também inclui a [continuação r9](investigations/port-contract-r9-20261019.md):
remapeamento PM4 reescrito, onze decisões de geometria no contrato Quasar,
regra DCC/MSAA e retirada de dois macros sem uso. Passam 4.981.600 pares host
e 33.600 controles r8. O teste no celular fica pendente; as buscas mantêm
dez janelas e 42 linhas curtas revistas, sem certificar origem independente.

A [revisão ampliada r8](investigations/port-policy-residuals-r8-20261019.md) acrescentou:
duas integrações reescritas, 33.600 pares host e build Android concluída.
A validação desta biblioteca no celular fica pendente. A busca entre arquivos
mantém 12 coincidências revistas e não certifica zero origem Jim.

Também inclui a [sétima rodada das políticas do port](investigations/port-policy-schema-r7-20261019.md),
com schemas explícitos, dispatch agrupado e exportações geradas: 9 → 0 no
comparador textual. A revisão mantém as atribuições e separa nomes/representação
de implementação; zero não certifica autoria exclusiva.
O [candidato seguinte](investigations/bc7-astc8-option-20261019.md) acrescenta
BC7→ASTC 8×8 por `QUASAR_BC7_ASTC_8X8=1`, desligado por padrão.

Este diretório concentra informação vigente e índices. Relatos antigos ficam
em `archive/documentation/`, separados da leitura do dia a dia.

| Procurando | Entrada |
| --- | --- |
| Estado vigente | [current-status](current-status.md) |
| BC4–BC7: padrões, compressão, RGB9E5 e alias | [Configuração e combinações](bcn-configuration.md) |
| Políticas residuais do port: candidato de 19/10 | [Sétima rodada, histórico e testes](investigations/port-policy-schema-r7-20261019.md) |
| Extensões Vulkan / extensions3 e extensions250 | [Contratos e contagens](../quasar/docs/vulkan-extensions.md), [triagem de 20](../quasar/docs/vulkan-extension-expansion.md), [provas extensions3](../data/devices/SM-S926B/2026-10-06-vulkan-extensions-37/RESULTS.md), [lote 250](../data/devices/SM-S926B/2026-10-06-vulkan-extensions-250/RESULTS.md) |
| Cuphead/perf6 retornou / candidato perf6-r2 | [0039 e A/B causal](../data/devices/SM-S926B/2026-10-06-cuphead-name-35/RESULTS.md), [pacote](../packages/quasar940-adrenotools/perf6-r2/README.md) |
| Perf6 revisado / perf6-r1 | [Auditoria e resultados](../data/devices/SM-S926B/2026-10-06-perf6-audit-34/RESULTS.md), [pacote](../packages/quasar940-adrenotools/perf6-r1/README.md) |
| ASTC testado no 940, qualidade ainda aberta | [Controle UNORM/transcode e limites](../data/devices/SM-S926B/2026-10-05-astc-device-32/RESULTS.md) |
| Geom8 / BCn interno corrigido | [0030/0031](../quasar/radv-integration/mesa-26.3-devel/bcn-decode-20261005/README.md), [540 casos](../data/devices/SM-S926B/2026-10-05-bcn-0030-28/RESULTS.md) |
| FPS / perf1 experimental | [Medições e limites](../data/devices/SM-S926B/2026-10-05-performance-0031-29/RESULTS.md), [A/B separado](../packages/quasar940-adrenotools/perf1/README.md) |
| Lt2 com mais FPS que geom7 | [Diferenças do guard e marcadores; causa ainda OPEN](investigations/rdr2-vulkan/geom7-vs-lt2.md) |
| 0.2.5 / geom2 (sondas PASS; RDR2 FAIL) | [0025](../quasar/radv-integration/mesa-26.3-devel/geometry-ngg-only-20261004/README.md), [fechamento nativo](../data/devices/SM-S926B/2026-10-04-geometry-0025-closure-16/RESULTS.md) |
| RDR2 / ERR_GFX_STATE (causa física OPEN) | [Investigação](investigations/rdr2-vulkan/README.md), [hang/reset capturado](../data/devices/SM-S926B/2026-10-05-rdr2-diag1-20/RESULTS.md) |
| RDR2 diag3 / comparação com 920 old | [Captura e limites](../packages/quasar940-adrenotools/rdr2-diag3/README.md), [build/controle/entrega](../data/devices/SM-S926B/2026-10-05-rdr2-diag3-capture-22/RESULTS.md) |
| BC1–BC3 / revisão prioritária | [120 pares exatos com camada original](../data/devices/SM-S926B/2026-10-04-bcn-native-closure-18/RESULTS.md), [camada experimental, sem substituir a original](../packages/bcn-layer/EXPERIMENTAL.md) |
| Geom3 / BCn experimental opt-in | [Ativação do companion](../packages/quasar940-adrenotools/geom3/README.md), [estado compute PASS / matriz final interrompida](../data/devices/SM-S926B/2026-10-04-geom3-bcn-19/RESULTS.md) |
| Cuphead 0.2.3 (resolvido) | [Investigação](investigations/cuphead-0.2.3/README.md), [resultados](../data/devices/SM-S926B/2026-10-03-cuphead-bcn-layer-14/RESULTS.md) |
| Investigações | [Índice](investigations/README.md) |
| Organização e caminhos | [Mapa](repository-layout.md) |
| Contratos do módulo | [Docs técnicas](../quasar/docs/README.md) |
| Compilação e patches | [Build](../quasar/BUILDING.md), [série Mesa](../quasar/radv-integration/mesa-26.3-devel/README.md) |
| Resultados | [Dados por aparelho](../data/devices/README.md) |
| Referências | [Comparações](references/README.md) |
| Política de prova | [Validação e evidência](validation-and-evidence.md) |
| Arquitetura histórica | [Capítulos](architecture/README.md) |
| Resumos antigos | [Arquivo](history/README.md) |
| Manutenção | [Auditoria](maintenance/2026-10-03-repository-audit.md) |

Datas antigas não invalidam um contrato técnico; mas um “estado atual” antigo
não deve competir com o resumo vigente. Não criar novos arquivos STATUS.
