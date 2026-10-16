# Archived status checkpoints

Dated content of the former `docs/current-status.md` page.
The active status is [here](../../status/STATUS.md).

# Estado vigente — 15/10/2026

Entrega atual: [v0.4.1 — BCn exato próprio](../../packages/quasar940-adrenotools/quasar4-own-bcn-20261015/README.md), SHA `2140c7fb…`, entregue ao Download com hash conferido e selecionado no contêiner 1 com backup. Kernels e controlador exatos BC4/BC5/BC6H/BC7 passam à implementação Quasar. A base Mesa permanece `3c51dc0c`, com fonte no repositório e nova ABI v9. Carriers experimentais e outros componentes de compatibilidade ainda contêm contribuições JimVulkan; tabelas e créditos Mesa/Intel preservados.

Passaram 151 controles nativos, 40 pares de materiais com referência CPU e 300 mil blocos BPTC no host. O ensaio de upload frente à v0.4.0 teve BC4 6,5% mais lento e tempos BC5/BC7 9,8%/11,2% menores, com DVFS automático. Não é ganho geral de FPS. [Evidências e limites](../../data/devices/SM-S926B/2026-10-15-own-bcn/README.md).

O laboratório Windows executou o probe de CPU x64/FEX e x86/WOW64 FEX/Box64, mas não obteve PASS DX11/DX12. A tentativa no contêiner Proton 9 não gerou resultado D3D; esse método foi encerrado por orientação do usuário. Jogos, apresentação por Wine e os defeitos específicos de materiais/sombras seguem pendentes. [Diagnóstico completo](../investigations/own-bcn-runtime-20261015.md). As entradas seguintes são checkpoints históricos.

Entrega atual: [v0.4.0 — Mesa no repositório](../../packages/quasar940-adrenotools/quasar4-mesa-runtime-20261015/README.md), SHA `328115de…`. A base avança para `3c51dc0c` e a árvore `mesa/` completa passa a ser a fonte principal da build. BCn do Jim integrado como referência inicial, com BC4/BC5 exatos em shader Quasar; BC6H/BC7 e carriers comprimidos ainda contêm código dele. Os carriers BC3/EAC com perda de qualidade ficam opt-in. PWS/barriers da 940 e correções das v0.3.3–v0.3.7 preservados no rebase.

Passaram 158 registros do hash final: matriz BCn de 120 casos, 18 casos de cópia pelo Wrapper e controles gerais, com contadores estáveis. Em três pares sintéticos, as medianas de upload BC4/BC5/BC7 caíram 12,1%/9,9%/62,0% frente à v0.3.7, com DVFS automático. Não são números de FPS de jogos. [Evidências e limites](../../data/devices/SM-S926B/2026-10-15-mesa-runtime/README.md). FEX/DXVK atuais identificados, cache FEX aplicado com backup; VKD3D 3.0.1 ARM64EC preparado para validação separada. [Auditoria dos runtimes](../investigations/runtime-audit-20261015.md).

Permanece pendente substituir integralmente BC6H/BC7 por código próprio, validar jogos DX11/DX12/Proton e reproduzir os defeitos de materiais/sombras. O laboratório Windows isolado falhou ao inicializar o Wine antes do probe, sem conclusão sobre os jogos. Wave64 nativo e fallback passaram na 940; a alternativa permanece opt-in. RT/offsets específicos do 920 não foram tratados como defeitos comprovados na 940. Os parágrafos a seguir preservam os checkpoints anteriores, incluindo a interrupção temporária da migração.

Entrega atual: [v0.3.7 — limites de arrays](../../packages/quasar940-adrenotools/quasar4-array-bounds-20261015/README.md), SHA `889b1e…`, copiada para Download com hash conferido em 15/10 às 13:25 (Brasília). A análise NIR passa a resolver cópias bit-exatas do índice antes de calcular seu limite. No N-body grupo 256, a memória compartilhada compilada cai de 16 para 4 KiB. Em três pares de execuções com clock e limite iguais nas 42 amostras, o cálculo pesado isolado passou de 10,246 para 9,110 ms frente à v0.3.6: **11,1% menos tempo de GPU**. Passaram 17 registros do binário final, incluindo 20 novos casos de arrays; contadores de falha estáveis. O cache tem nova identidade. [Resultados, controles e protocolo](../../data/devices/SM-S926B/2026-10-15-array-bounds/README.md). Faux v0.3.7 e ganho de FPS total ainda não foram medidos.

As telas enviadas pelo usuário às 11:52 mostram a v0.3.6 à frente do stock nas cinco cenas consideradas pelo aplicativo e à frente do RADV do Jim em quatro delas naquela rodada. O N-body pesado ficou 5% mais lento que o Jim: 12,47 contra 11,84 ms. Essa diferença motivou a v0.3.7; o ganho isolado acima ainda não estabelece o resultado no Faux completo. O agente não operou nem alterou o app ou as configurações do celular. A base Mesa e o BCn continuam anteriores, com a migração separada pendente.

Entrega anterior: [v0.3.6 — compute](../../packages/quasar940-adrenotools/quasar4-compute-perf-20261015/README.md), SHA `ad3e5a…`, copiada para Download com hash conferido em 15/10 às 11:37 (Brasília). O limite agressivo de desenrolamento de loops compute da 940 passa de 128 para 256, com nova identidade de cache. Em três pares de execuções, o cálculo isolado N-body grupo 256/shared 1024 reduziu o tempo de GPU em 15,4% na carga normal e 18,0% na pesada frente à v0.3.5. Passaram 15 registros do binário final, incluindo compute, OIT, HDR, limpezas, desenhos, BufferQueue e identidade do cache; contadores de falha estáveis. [Resultados, controles e protocolo](../../data/devices/SM-S926B/2026-10-15-compute-performance/README.md).

A tela anterior da v0.3.5 mostrou **5% mais lento no geral**, N-body pesado 17% e OIT 10% mais lentos, HDR 6% mais rápido e subpasses praticamente empatados. Isso é observação do aplicativo, sem acesso ao JSON privado nem recálculo da média. Faux v0.3.6 estava pendente naquela entrega; as telas posteriores são registradas acima. As tentativas de melhorar OIT não tiveram ganho consistente e não foram incorporadas.

Entrega anterior: [v0.3.5 — limpeza linear e cache de opções](../../packages/quasar940-adrenotools/quasar4-performance-20261015/README.md), SHA `61093c…`, copiada para Download com hash conferido em 15/10 às 10:48 (Brasília). Adapta o experimento de preenchimento do Jim para loadOps completos em superfícies realmente lineares com pelo menos 1 MiB e elimina a trava global das consultas já armazenadas. Em três comparações por política, a limpeza linear caiu aproximadamente 40% em 512×512, 26% em 1080p e 23% em 4K. São cargas isoladas, sem ganho de FPS total estabelecido. O cache melhora com concorrência/listas maiores; o pequeno caso de uma thread ficou cerca de 3% mais lento no microbenchmark. [Resultados e limites](../../data/devices/SM-S926B/2026-10-15-performance/README.md).

Na entrega v0.3.5 passaram 13 registros nativos, incluindo 11 casos de limpeza com todos os pixels e sentinelas conferidos, desenho completo e com scissor, HDR, N-body e duas swapchains GPU-only. O probe de apresentação liberava command buffers duas vezes; foi corrigido e as duas apresentações foram reexecutadas. As evidências novas substituem essa verificação antiga. Os contadores de falha de GPU permaneceram estáveis. Faux v0.3.5 estava pendente naquela entrega; a tela e os logs posteriores são registrados acima. Jogos, CTS e scanout físico seguem pendentes. Não houve operação do Faux nem mudança de rotação, clocks ou política térmica. A base Mesa e o BCn permanecem os da v0.3.4; a migração separada segue em andamento.

Entrega anterior: [v0.3.4 — tradução de registradores na CPU](../../packages/quasar940-adrenotools/quasar4-cpu-map-20261015/README.md), copiada para Download com hash conferido em 15/10 às 08:30. Uma tabela direta substitui a busca binária, com 332.800 comparações equivalentes e microbenchmark cerca de 9,6 vezes mais rápido nessa função isolada. O binário passou em oito famílias de renderização. Os registros antigos de apresentação GPU-only 1440×3120/64×64 foram substituídos pela verificação com o probe corrigido descrita acima. Isso não estabelece ganho de FPS nem a recuperação dos 23% mostrados pelo Faux. A seleção e a execução do Faux continuam com o usuário; não houve interação com o app. [Evidências e limites](../../data/devices/SM-S926B/2026-10-15-cpu-map/README.md).

Após execução pelo usuário, a v0.3.4 mostrou **51/51 verificações aprovadas**. O primeiro benchmark foi inválido: duas de três rodadas OIT e uma cena instável. A inspeção de uma cópia local do APK identificou o gatilho: a mudança de orientação recria o launcher, que avança a sessão após 1,5 s e encerra o processo nativo ainda em teste. Com a orientação temporariamente estabilizada, o usuário iniciou outra rodada e os logs registraram **24 resultados, três por cena/carga, incluindo OIT 3/3**. A validade do relatório privado dessa rodada não foi capturada. O estado original de rotação automática foi restaurado e conferido. App e driver não foram alterados; trata-se de um contorno da transição de orientação. [Diagnóstico e evidências](../../data/devices/SM-S926B/2026-10-15-faux-first-round/README.md).

A tela da [v0.3.3](../../packages/quasar940-adrenotools/quasar4-swapchain-usage-20261015/README.md), capturada sem operar o app, mostrou 51 verificações contra 48 do sistema e 23% mais lento na comparação: duas cenas mais rápidas e três mais lentas. Logs existentes confirmam a execução do benchmark com o pacote `046e44…`. A média exibida não foi recalculada porque o JSON privado não estava acessível. A v0.3.4 preserva a correção AHB de swapchain, os shaders e a sincronização da v0.3.3; jogos, CTS e scanout físico não certificados.

Histórico: a v0.3.2 foi selecionada pelo usuário e continuou falhando no FauxVkTest com `ErrorInvalidDrmFormatModifierPlaneLayoutEXT`. O import direto 1440×3120 testado anteriormente passou, mas não cobria a criação da swapchain GPU-only. A v0.3.2 e a v0.3.3 com workaround desligado reproduzem a falha no novo probe. [Investigação e limites corrigidos](../../quasar/radv-integration/magellan-quasar4-swapchain-usage/README.md).

A [migração Mesa/BCn e integração dos faltantes do Jim](../plans/2026-10-15-jim-bcn-mesa.md) foi iniciada e deixada em andamento para depois da correção de swapchain, por orientação do usuário. A árvore `mesa/` no workspace está incompleta e não participa da build v0.3.7.

Versão anterior: [v0.3.1 — revisão dos resíduos](../../packages/quasar940-adrenotools/quasar4-owned-residual-20261014/README.md). A [auditoria corrigida](../../reports/audits/jimvulkan-residual-review-20261014/README.md) registra 206 linhas coincidentes, incluindo código executável de compatibilidade; não afirma “zero Jim”. Novas políticas e testes MSAA foram acrescentados. Seleção do driver no launcher não alterada naquela entrega.

As entradas abaixo preservam o histórico anterior.

O ZIP v0.3.1 foi enviado ao Download do SM-S926B em 14/10 às 21:23 (Brasília), com hash conferido após a transferência. [Registro e hashes](quasar-v031-delivery-20261014.md). A importação/seleção no launcher não foi executada por essa entrega.

Histórico: [Quasar v0.3.0 — substituições auditadas](../../packages/quasar940-adrenotools/quasar4-owned-20261014/README.md). A [revisão dos 66 arquivos](../../reports/audits/jimvulkan-replacement-20261014/README.md) registra 47 substituições e 19 preservações de upstream, hardware ou interfaces. Permanecem 271 linhas coincidentes, sem reivindicação de autoria exclusiva. A biblioteca passou em 20 cenários raster, 26 BC, 15 controles e quatro pares ASTC no SM-S926B; contadores de falha estáveis. Jogos, CTS, scanout físico e ganho de desempenho não certificados. Driver selecionado no launcher não alterado.

Os dados abaixo preservam a entrega Paridade anterior e seu escopo histórico.

Entrega anterior no telefone: [Quasar v0.2.7 Paridade](../../packages/quasar940-adrenotools/quasar4-parity-20261014/README.md).
Fonte: [perfil Paridade](../../quasar/radv-integration/magellan-quasar4-parity/README.md),
23 patches e 154 fontes alterados sobre Mesa `e1f3f372c4a661cd0e71a0cdafc4d469d56ecf35`.
O pacote foi copiado para Download e conferido pelo hash. Não foi selecionado
ou instalado por esta entrega; o estado selecionado no telefone não foi inferido.

## Capacidades e implementação

| Área | Estado observado / limite |
| --- | --- |
| Identidade | GPU integrada, valor Vulkan 1; classificação não muda o hardware |
| Filas | Uma família, quatro filas, `flags=31`; submissões comuns com readback e protegidas com conclusão passaram |
| Proteção | `protectedMemory=1`, `pipelineProtectedAccess=1`, heap Samsung seguro de 64 MiB e tipos `flags=33`; CPU mmap recusado |
| Extensões | As 13 ausentes na união RADV/stock presentes; features opcionais seguem as combinações efetivamente implementadas |
| BCn | IDs 131–146 exportados; BC1–BC3 nativos, BC4–BC7 por computação; ASTC opt-in; min/max em BC4–BC7 desabilitado |
| Matrizes cooperativas | FP16×FP16 + FP32 → FP32, 16×16×16, ALU de subgrupo 32/64; 256 resultados por caso conferidos na CPU |
| GPA | Sessões de timestamps, clone, reset e reutilização de comandos; contadores, SPM, SQTT e controle de clocks desabilitados |
| Layouts unificados | Cor, D16/D32 e MSAA4/resolve validados; opt-in desliga metadados de compressão nas imagens comuns; vídeo opcional falso |
| Apresentação | AImageReader/BufferQueue com pixels conferidos; IDs, espera, manutenção, compressão e latest-ready passaram; scanout físico não medido |

Os 64 MiB têm função para recursos protegidos e não são RAM adicional ou
evidência de ganho em jogos. O heap comum adicional da versão antiga não
deve ser confundido com este heap protegido.

## Evidência por binário

- Driver entregue `9ee251468de4…`: 33 registros PASS e oito pares BC1–BC3 exatos contra Samsung; dois SKIP de min/max.
- Revisão nativa anterior `a1922a7f8ad2…`: 232 pares exatos / 464 execuções, incluindo filtros, mips, arrays/3D, alpha e três APIs de upload.
- Contadores finais estáveis: GHG=1 e GPF=1 já existiam; os outros quatro contadores ficaram em zero.
- A tentativa de memória protegida por GEM genérico reiniciou o aparelho; foi substituída pelo heap DMA seguro Samsung antes da entrega.
- O descritor experimental BC4 produziu erro e foi abandonado. O resultado externo com endpoints iguais não prova decodificação nativa; silício permanece em investigação.

[Validação final pública](../../data/devices/SM-S926B/2026-10-14-parity-final/public/validation.json)
· [BC1–BC3](../investigations/bc123-review-20261014.md)
· [Histórico e tentativas](quasar4-parity-20261014.md).

## Pendências

Jogos/CTS, desempenho e estabilidade ampla não foram validados por esta
bateria. Defeitos de materiais/sombras do RE2, a assertion Wine de apresentação,
teste físico da política de memória no S24 de 8 GB e regressão de RDR2/Cuphead
continuam separados. Native BC4–BC7 requerem probes não degenerados, código e
logs reproduzíveis; não habilitar descritores experimentais por anúncio.
O [GPUinfo 52457](https://vulkan.gpuinfo.org/displayreport.php?id=52457) é um
snapshot anterior, não o relatório do pacote Paridade.
