# Plano para 15/10/2026 — JimVulkan, BCn e fonte Mesa

Registrado em 14/10/2026 a pedido do usuário. Implementação iniciada em 15/10 e interrompida para priorizar a falha de swapchain do FauxVkTest, conforme orientação posterior do usuário.

## Checkpoint de 15/10

**Checkpoint final da integração:** [v0.4.0](../../packages/quasar940-adrenotools/quasar4-mesa-runtime-20261015/README.md) compila pela árvore `mesa/` incluída no repositório, com base `3c51dc0c`, referência BCn integrada, RGTC exato próprio e preservação do protocolo PWS da 940. Passaram 158 registros nativos, incluindo 120 casos BCn e 18 pelo Wrapper. [Decisões sobre cada candidato do Jim](../../quasar/radv-integration/vendored-mesa-20261015/README.md) · [Box64/FEX/Proton/DXVK/VKD3D](../investigations/runtime-audit-20261015.md). A substituição própria de BC6H/BC7 e a validação em jogos permanecem etapas posteriores; não há afirmação de independência completa do Jim. Os tópicos abaixo registram o checkpoint intermediário anterior à retomada autorizada.

- A ponta do Jim continua em `e4b202ed06e1cf0170d436e01b0ff633036de7d6`.
- Destino Mesa consultado no upstream: `3c51dc0c602d6370e18ac1bfe7e6f6c68416fbbf`, de 15/10/2026. A versão nominal ainda é `26.3.0-devel`; a atualização é de revisão real, sem inventar um número novo.
- A árvore `mesa/` foi extraída no workspace e recebeu a primeira integração das adaptações existentes e do BCn do Jim. **É trabalho incompleto, sem build ou certificação, e não é a fonte da correção de swapchain.** Permanecem adaptação dos barriers novos, revisão dos merges, compilação e testes.
- Registros locais em `quasar/build-mesa-jim-20261015/`: identidade do archive, conflitos e hashes das fontes BCn emprestadas. Nenhuma entrega baseada nessa árvore foi produzida.
- A falha `createSwapchainKHR: ErrorInvalidDrmFormatModifierPlaneLayoutEXT` foi corrigida na v0.3.3. A prioridade posterior do usuário passou a ser desempenho sem alterar/operar o Faux. A entrega atual é a v0.3.7, copiada para Download em 15/10 às 13:25 com hash conferido: correção da análise NIR de limites de arrays, redução repetida de 11,1% no tempo de GPU do N-body pesado isolado frente à v0.3.6 e 17 registros nativos aprovados, incluindo 20 novos casos de arrays. [Entrega e limites](../../packages/quasar940-adrenotools/quasar4-array-bounds-20261015/README.md). As telas anteriores da v0.3.6 mostraram cinco vitórias contra o stock e quatro contra o Jim nas cinco cenas consideradas naquela rodada; o N-body pesado ficou 5% atrás do Jim. O resultado completo da v0.3.7 no Faux ainda depende de teste pelo usuário. A base Mesa e o BCn continuam anteriores; as metas de integração abaixo não estão concluídas.

## Diretriz do usuário

1. Colocar no Quasar o que ainda falta em comparação com o [JimVulkan/radv-xclipse](https://github.com/JimVulkan/radv-xclipse), partindo da auditoria e conferindo a fonte dele durante a implementação.
2. **Usar inicialmente a implementação BCn do Jim como ponto de partida e referência de comparação; depois substituí-la por uma implementação nossa.** Esclarecimento do usuário em 15/10: o código dele é uma etapa inicial, e o objetivo final é código próprio, com oportunidade de melhorar a solução para a Xclipse 940. Validar primeiro o caminho de referência e substituir suas partes com comparações de correção, texturas e desempenho, mantendo os testes de regressão. Preservar atribuições e licenças das partes incorporadas ou derivadas e registrar a origem de cada mudança.
3. Passar a manter a **fonte Mesa diretamente no repositório do Quasar**, com as mudanças aplicadas nessa fonte, em lugar de depender de patches sobre um checkout externo como forma principal de manutenção. Preservar o histórico dos perfis e as evidências existentes.
4. **Atualizar a base/versão do Mesa.** Escolher e fixar o commit de destino ao começar o trabalho, verificando o upstream então disponível; a versão exata ainda não foi escolhida.
5. **Investigar o command buffer mencionado pelo Jim.** Examinar a preservação/restauração de pipeline, descritores, push constants e estado dinâmico durante operações meta de BCn, bem como barriers, flush/invalidação e ordenação dos uploads. A suspeita ainda não demonstra a causa das manchas. Reproduzir a falha em sequência delimitada antes de atribuir uma correção ao jogo; a referência sobre ACK da 920 não comprova a mesma limitação na 940.
6. **Testar a nova build, documentar e fazer commit/push.** Preservar a v0.3.7 como referência de comparação e retorno. Registrar versões, hashes, licenças, resultados de correção e desempenho, regressões e testes ainda pendentes. O commit/push desta frente foi solicitado pelo usuário em 15/10; publicar o conjunto concluído e revisado, preservando arquivos privados e mudanças alheias à entrega.

## Revisão posterior da execução de jogos

Acrescentada em 15/10 a pedido do usuário. Esta seção registra o escopo autorizado para a próxima revisão; não afirma que a auditoria ou as comparações já foram feitas. Compatibilidade e desempenho devem ser avaliados separadamente para cada caminho.

| Componente | Revisão solicitada |
| --- | --- |
| [Box64](https://github.com/ptitSeb/box64) | Identificar build e configuração efetivamente carregadas; examinar tradução de CPU, chamadas às bibliotecas nativas/Vulkan, concorrência e custo no thread crítico. Comparar estabilidade e tempos nas mesmas cenas, com o caminho de 32 bits identificado quando aplicável. |
| [FEX / FEXCore](https://github.com/FEX-Emu/FEX) | Conferir versão, backend, caches de tradução, precedência dos presets/ambiente e integração com Wine/Vulkan. Medir custo de CPU e estabilidade; comparar com Box64 somente em configurações realmente compatíveis. |
| [Proton](https://github.com/ValveSoftware/Proton) ARM64 e x86 | Inventariar a distribuição/fork real, arquitetura dos executáveis, Wine e DLLs carregadas. Distinguir x86 de 32 bits, x86-64, ARM64 e ARM64EC quando presentes; conferir quais partes são nativas e quais exigem tradução, sem presumir disponibilidade de uma build ARM64 pelo nome do pacote. Revisar inicialização, apresentação, sincronização e compatibilidade. |
| [DX11 / DXVK](https://github.com/doitsujin/dxvk) | Conferir versão e arquitetura das DLLs, caminho ICD/Wrapper/camada BCn, uploads copy/copy2, views, descritores, GPL/prologs e cache. Verificar imagem, abertura/estabilidade e tempos de frame, inclusive compilação fria e cache aquecido. |
| [DX12 / vkd3d-proton](https://github.com/HansKristian-Work/vkd3d-proton) | Conferir DLLs e DXGI efetivamente usados, requisitos de features versus comportamento, descritores, barriers/filas, heaps/residência, shaders e apresentação. Reproduzir materiais/sombras do RE2 e separar problemas de CPU, driver, tradução e memória. |

Box64 e FEX são caminhos alternativos de tradução a identificar em cada execução; não presumir uso simultâneo. O renderizador Vulkan nativo do RDR2 precisa de controle próprio e não serve de medição de DXVK ou VKD3D. Consultar os upstreams e as fontes das builds efetivamente instaladas ao começar cada revisão; não fixar versões apenas pela versão mais recente anunciada.

Para cada combinação suportada, registrar primeiro uma referência com jogo/cena, resolução, opções gráficas, driver, camada, runtime, caches e temperatura comparáveis. Medir imagem correta, inicialização, tempo até falha, distribuição dos tempos de frame, CPU/GPU e memória; separar primeira execução da execução aquecida. Mudar uma variável por comparação e registrar também ausência de ganho ou regressão. Pouco uso agregado de CPU/GPU não identifica sozinho o gargalo. Não alterar o Faux nem configurações globais do celular para realizar essa revisão.

## Fraquezas e lacunas que motivam o trabalho

- **Materiais e sombras em jogos:** há defeitos registrados no RE2 em versões anteriores, inclusive roupa molhada e plantas. O controle sem BC7 ASTC manteve o defeito da roupa; trocar o codec não é correção comprovada. Os mesmos cenários ainda precisam ser revalidados na v0.3.7. [Investigação](../investigations/re2-r8-materials-20261011.md).
- **BC4–BC7, memória e uploads:** o caminho entregue continua usando emulação compute e backings descomprimidos por padrão. A auditoria aponta alternativas de carriers e uploads a comparar; não há economia de RAM ou ganho em jogos demonstrado por essa troca. [Auditoria](../../reports/audits/jimvulkan-11-commits-20261014/README.md).
- **Estado e sincronização reais:** os probes passaram, mas não cobrem todas as sequências de um jogo. A hipótese do command buffer continua aberta; não retirar esperas ou invalidações apenas para melhorar o benchmark.
- **Wave64 e caminhos menos exercitados:** a auditoria de 14/10 identificou ausência de fallback geral para permutações entre as metades da wave. Revalidar essa diferença na fonte de cada candidato e testar lanes ativos/divergentes; não classificar todas as operações wave64 como defeituosas. RT/offsets e layouts Android externos também têm casos pendentes. A correção de swapchain v0.3.3 já entregue não deve ser contada novamente como ausente.
- **Execução completa CPU/Wine/tradutor/driver:** há observações anteriores compatíveis com dependências CPU, esperas e pressão de memória, sem isolamento causal suficiente para apontar Box64, FEX ou Proton como culpados. Falta a matriz comparativa de jogos. [Mapa anterior do RDR2 e limites](../investigations/rdr2-vulkan/performance-map-20261006.md).
- **Manutenção e validação ampla:** a árvore Mesa nova continua incompleta. Os ganhos nativos/Faux existentes não certificam jogos, CTS ou estabilidade prolongada, nem permitem declarar DX11 ou DX12 universalmente superiores/inferiores.

## Ponto de partida

- Entrega local atual: v0.3.1, perfil `magellan-quasar4-own-residual`.
- Base atual: Mesa `e1f3f372c4a661cd0e71a0cdafc4d469d56ecf35`, 26.3.0-devel.
- Referência Jim conferida nesta auditoria: `e4b202ed06e1cf0170d436e01b0ff633036de7d6`. Conferir novamente a ponta do repositório ao retomar.
- [Revisão dos 11 commits](../../reports/audits/jimvulkan-11-commits-20261014/README.md): distingue mudanças já equivalentes, candidatos e limitações da evidência.
- Candidatos relevantes: fallback wave64, política de buffers Android GPU-only, carriers/uploads BC e diferenças de RT/offsets que exigem ensaio na 940.
- BC4 UNORM no alpha de BC3, com swizzle R←A, está confirmado no Jim; o Quasar atual usa R8. O truque não foi integrado. BC4 SNORM exige seu caminho próprio.
- A causa das manchas/texturas em jogos continua aberta. Comparar a integração BCn e as sequências reais de upload/estado; não registrar a troca de BCn como correção comprovada antes de testá-la.

## Continuidade autorizada

Quando o trabalho for retomado, seguir estes objetivos e as preferências acima. A instrução anterior continua válida: se o ADB desaparecer, continuar fonte/build e os próximos pontos, marcando apenas a validação GPU dependente do aparelho como pendente. Não encerrar o trabalho apenas pela perda do ADB. Relatar separadamente o que foi implementado, compilado e realmente testado.

Este arquivo é uma anotação de planejamento; não agenda execução automática nem notificação.
