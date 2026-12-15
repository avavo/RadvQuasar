# VK_QUASAR_* — proposta de desempenho, execução e frames

Data original: 2026-10-11. Este documento preserva a **proposta de arquitetura e contrato**. Atualização 2026-10-12: as quatro famílias foram implementadas em um [SDK privado experimental](../extensions/README.md), com [candidato separado](../radv-integration/magellan-quasar-hints/README.md) e [testes de API/ADPF/GPU no aparelho](../../data/devices/SM-S926B/2026-10-12-quasar4/README.md). O contrato do SDK descreve o subconjunto efetivamente implementado; desempenho em jogos continua sem validação.

Os nomes, tipos, comandos e constantes `QUASAR` nos exemplos de desenho abaixo são provisórios e não são recursos Vulkan padronizados. Para nomes e suporte do candidato implementado, consulte o SDK acima. Recursos Vulkan já existentes são identificados com suas referências oficiais. A disponibilidade no registry não demonstra disponibilidade no Xclipse ou no caminho loader/Wrapper.

## 1. Resumo executivo

Recomenda-se uma família com quatro contratos públicos independentes, com dependências explícitas, em vez de uma extensão para cada intenção:

| Família proposta | Responsabilidade |
| --- | --- |
| `VK_QUASAR_performance_hints` | Preferência DEFAULT/HIGH/MAX, objetivo energético/sustentado e feedback de trabalho por sessão. Defaults por queue, sem MHz na interface. |
| `VK_QUASAR_execution_hints` | Características do submit: latência/throughput, custo estimado, criticidade e perfil de recursos. |
| `VK_QUASAR_frame_control` | Identificação de frames, período, orçamento, deadlines e relatórios. Pacing assistido e vínculo com apresentação são features opcionais. |
| `VK_QUASAR_performance_telemetry` | Amostras e decisões com validade, origem, escopo e idade. Sensores físicos são opcionais. |

Um quinto contrato, `VK_QUASAR_frequency_control`, ficaria reservado para investigação futura de controle autorizado de frequência. Não pertence ao MVP. Um backend pode usar devfreq internamente para atender hints sem expor essa extensão ao aplicativo.

O Eden solicita uma meta; o Quasar seleciona uma ação admissível; Android, kernel e firmware conservam a autoridade sobre potência, temperatura e execução. HIGH não significa prioridade global alta; MAX não significa frequência máxima fixa; baixa latência não significa um deadline garantido.

**Fatos verificados:** Vulkan já possui prioridades de queues, metadados de fronteira de frame, consultas de desempenho e mecanismos de timing de apresentação. ADPF fornece sessões e durações alvo/reais. Devfreq é uma infraestrutura Linux de DVFS. [Prioridades Vulkan](https://docs.vulkan.org/spec/latest/chapters/devsandqueues.html), [ADPF](https://developer.android.com/games/optimize/adpf), [devfreq](https://docs.kernel.org/driver-api/devfreq.html).

**Hipótese a testar:** metadados explícitos de um emulador podem melhorar a antecipação de carga e a escolha entre economia, latência e throughput no Quasar. Nenhum ganho de FPS, potência ou latência é assumido.

**Recomendação:** validar primeiro medição, ownership e tradução para APIs públicas; só depois incorporar mecanismos privilegiados ou específicos do SGPU.

### Relação com a implementação local

O driver local reconhece Xclipse 940/MAGELLAN e Xclipse 540/ARIEL. A renderização de um triângulo Vulkan passou no A56 com o ICD Quasar e cache de shaders habilitado; veja a [evidência](xclipse-540-a56-validation-20261214.md). Isso valida o caminho básico de renderização, sem afirmar resultados de CTS ou desempenho em jogos. O [perfil MAGELLAN](../radv-integration/magellan-940/README.md) documenta ajustes e testes específicos da 940. A origem RDNA 3 da 940 é documentada pela [Samsung](https://semiconductor.samsung.com/processor/mobile-processor/exynos-2400/), mas não prova equivalência de scheduler, power management, firmware ou UAPI com GPUs AMD de desktop.

No [patch consolidado](../radv-integration/magellan-940/quasar-magellan.patch), o arquivo adicionado `src/vulkan/runtime/vk_xclipse_adpf.c` cria uma sessão ADPF compartilhada no processo, seleciona threads e usa um alvo configurado por FPS, com default de 30. `vk_xclipse_adpf_frame()` reporta o intervalo entre marcadores via `APerformanceHint_reportActualWorkDuration`. Os hooks usam `QueueSignalReleaseImageANDROID` ou uma heurística de submit sem command buffers e com fence no caminho WSI em camadas.

**Inferência da leitura do código:** esses intervalos podem incluir pacing/esperas e não medem diretamente execução da GPU. Submits vazios com fence não identificam universalmente uma apresentação. A nova API deve fornecer fronteiras explícitas, permitir atualizar metas e separar streams; sua existência não prova efeito de DVFS. A aplicação deve poder assumir o ownership do ADPF, suprimindo a sessão inferida sobre a mesma carga.

O arquivo público local `vendor/SM-S926B-opensource/SM-S926B_16_Opensource/Kernel/kernel/drivers/gpu/drm/samsung/gpu/sgpu/sgpu_devfreq.c`, em `sgpu_devfreq_target`, lê limites PM QoS e seleciona OPPs. Isso comprova uma integração no fonte recebido; não comprova permissões de sysfs, correspondência com o kernel instalado ou controle utilizável por um APK.

## 2. Avaliação de cada extensão inicial

Os quatro grupos solicitados continuam úteis para organizar conceitos; não precisam corresponder a doze unidades de extensão.

### Núcleo

| Extensão inicial | Finalidade e usuário principal | Benefício esperado | Limitações e dependência |
| --- | --- | --- | --- |
| `VK_QUASAR_queue_perf_hint` | Renderer/emulador informa DEFAULT, HIGH ou MAX como default de uma queue. | Expressa intenção sem expor DVFS. | Recurso físico pode ser compartilhado por queues/processos; benefício depende de um caminho de política. Não assegura isolamento, clock ou prioridade. Incorporar a `performance_hints`. |
| `VK_QUASAR_gpu_clock` | Ferramenta de laboratório/integrador solicita piso, teto ou alvo de frequência. | Experimentos controlados e políticas explícitas quando autorizadas. | Depende de OPPs, permissões, unidades e backend. Requisição não é frequência observada. Evitar clock fixo e qualquer tensão/overclock. Adiar e renomear para `frequency_control`. |
| `VK_QUASAR_performance_state` | Aplicativo escolhe POWER_SAVE, BALANCED, PERFORMANCE ou MAX. | Presets compreensíveis ao usuário. | Duplica queue_perf_hint e confunde preset com estado físico. Converter em presets do aplicativo, traduzidos para preferência e objetivo energético. Não expor outro setter. |

### Frame

| Extensão inicial | Finalidade e usuário principal | Benefício esperado | Limitações e dependência |
| --- | --- | --- | --- |
| `VK_QUASAR_frame_timing` | Loop do emulador informa início, orçamento e resultados de um frame identificado. | Alimenta adaptação com fronteiras conhecidas. | Início/fim de chamada host não significam início/fim da GPU nem scanout. Necessita IDs, domínio de tempo e leitura assíncrona de medidas. Base de `frame_control`. |
| `VK_QUASAR_frame_pacing` | Loop de apresentação pede cadência estável. | Evita produzir frames cedo demais e acúmulo na apresentação. | Exige cooperação do loop e WSI; o ICD pode não possuir o swapchain. Reutilizar mecanismos Vulkan/Android e oferecer conselho opcional, sem inserir sleeps ocultos em submits. |
| `VK_QUASAR_low_latency` | Aplicação interativa prioriza latência de entrada até apresentação. | Pode reduzir antecipação e profundidade de frames em voo. | Pode sacrificar throughput e aumentar risco de frame perdido. Não muda present mode nem descarta frames silenciosamente; não elimina SurfaceFlinger, VSYNC ou scanout. Incorporar a `frame_control`. |

### Sistema

| Extensão inicial | Finalidade e usuário principal | Benefício esperado | Limitações e dependência |
| --- | --- | --- | --- |
| `VK_QUASAR_adaptive_performance` | Emulador fornece orçamento e duração real da carga recorrente. | Permite adaptação guiada por meta, não só utilização instantânea. | FPS alvo sozinho é insuficiente. CPU, GPU, dependências e espera devem ser diferenciadas. ADPF varia por versão/capacidade; não é setter universal de clock GPU. Integrar o contrato de feedback em `performance_hints`. |
| `VK_QUASAR_thermal_hint` | Aplicação de sessão longa informa preferência por desempenho sustentado. | Favorece estabilidade ao longo da sessão. | Não controla temperatura máxima, cooling device ou autoridade de DVFS. SUSTAINED é um objetivo; PERFORMANCE/MAXIMUM duplicam preferências. Incorporar objetivo SUSTAINED em `performance_hints`. |
| `VK_QUASAR_performance_query` | Emulador e ferramentas consultam medidas e restrições. | Explica frames perdidos e limitações de política. | Sensores, autorização, precisão e custo variam. Estado térmico do aparelho não equivale a temperatura da GPU. Renomear para `performance_telemetry`, evitando confusão com query pools KHR. |

### Execução

| Extensão inicial | Finalidade e usuário principal | Benefício esperado | Limitações e dependência |
| --- | --- | --- | --- |
| `VK_QUASAR_queue_priority` | Aplicativo estabelece preferência relativa de execução. | Pode favorecer trabalho sensível a latência sob contenção. | Sobrepõe prioridades Vulkan existentes. Não há garantia de preempção ou execução mais rápida; níveis globais podem exigir privilégios. Remover do conjunto inicial; reutilizar Vulkan. |
| `VK_QUASAR_execution_hint` | Renderer caracteriza trabalho curto, pesado, contínuo ou crítico. | Dá contexto a políticas de batching/despertar/recursos. | Descrições são estimativas; número de comandos não mede custo. A ação depende do scheduler/backend. Não muda correção, sincronização ou ISA. Manter como `execution_hints`. |
| `VK_QUASAR_submit_hint` | Thread de submissão associa contexto a uma instância de submit. | Escopo preciso, inclusive quando uma queue alterna cargas. | Não precisa de extensão própria: é a estrutura `pNext` de `execution_hints` em `VkSubmitInfo2`. O driver copia metadados durante a chamada. |

### Conceitos adicionais solicitados

| Extensão inicial | Finalidade e usuário principal | Benefício esperado | Limitações e dependência |
| --- | --- | --- | --- |
| `VK_QUASAR_cpu_gpu_balance` | Emulador indica CPU_BOUND, GPU_BOUND, MIXED ou UNKNOWN. | Evita perseguir clock GPU diante de gargalo CPU. | Um palpite não substitui medidas e pode envelhecer; orçamento térmico é compartilhado. Campo de feedback em `performance_hints`, sem setter independente. |
| `VK_QUASAR_queue_latency_hint` | Renderer define default LATENCY ou THROUGHPUT na queue. | Reduz repetição por submit. | Sem garantia de preempção, hardware dedicado ou efeito global. Default de `execution_hints`, sobrescrito por submit. |
| `VK_QUASAR_frame_deadline` | Loop informa quando o resultado deve estar pronto. | Expressa urgência melhor que MAX permanente. | Separar conclusão da GPU de apresentação desejada; definir relógio, expiração e erro de previsão. Campo de `frame_control`. |
| `VK_QUASAR_frame_boost` | Emulador sinaliza um pico isolado de trabalho. | Pode permitir preparação antecipada e breve aumento de recursos. | Efetividade e tempo de resposta dependem do sistema. Restrito a um frame/lease e sujeito a cotas. Incorporar solicitação transitória; não garantir mais clock. |
| `VK_QUASAR_emulation_hint` | Tradutor informa natureza da carga. | Contexto para profiling e políticas experimentais. | EMULATOR é amplo demais para determinar otimização. Manter rótulo opcional em `execution_hints`; só separar quando existir semântica específica comprovada. |

### Recursos existentes que a proposta deve respeitar

- `VkDeviceQueueCreateInfo::pQueuePriorities` já oferece prioridade relativa. `VK_KHR_global_priority`, promovida a Vulkan 1.4, acrescenta prioridade global e consulta; criação pode ser recusada por falta de privilégios. [Referência KHR](https://docs.vulkan.org/refpages/latest/refpages/source/VK_KHR_global_priority.html).
- `VK_EXT_frame_boundary` agrupa submits em frames para ferramentas; não estabelece um deadline nem uma política de desempenho. Reutilizar IDs/markers quando possível. [Referência EXT](https://docs.vulkan.org/refpages/latest/refpages/source/VK_EXT_frame_boundary.html).
- `VK_GOOGLE_display_timing` e `VK_EXT_present_timing` expõem informações e agendamento de apresentação quando suportadas. Não criar um equivalente QUASAR completo. O EXT possui suas próprias dependências, incluindo `present_id2`; consultá-las no caminho real. [GOOGLE](https://docs.vulkan.org/refpages/latest/refpages/source/VK_GOOGLE_display_timing.html), [EXT](https://docs.vulkan.org/refpages/latest/refpages/source/VK_EXT_present_timing.html).
- Swappy já coordena pacing Android com timestamps e fences. Só um componente deve controlar a cadência. [Android Frame Pacing](https://developer.android.com/games/sdk/frame-pacing).
- `VK_QCOM_queue_perf_hint` é uma extensão publicada que trabalha com constraints relacionadas a frequência e estado persistente da queue. Aproveitar escopo, reset e descoberta de suporte como ideias; definir HIGH/MAX do Quasar como preferências abstratas. [QCOM](https://docs.vulkan.org/refpages/latest/refpages/source/VK_QCOM_queue_perf_hint.html).
- `VK_SEC_throttle_hint` e `VK_SEC_amigo_profiling` não fornecem contrato público suficiente para um emulador: a documentação orienta aplicações a evitá-las e limita seu uso a ambientes conhecidos. Não presumir acesso ao scheduler Samsung por anunciar seus nomes. [Throttle](https://docs.vulkan.org/refpages/latest/refpages/source/VK_SEC_throttle_hint.html), [Amigo](https://docs.vulkan.org/refpages/latest/refpages/source/VK_SEC_amigo_profiling.html).

## 3. Consolidação, nomes e semântica

| Destino | Absorve | Decisão |
| --- | --- | --- |
| `performance_hints` | queue_perf_hint, adaptive_performance, cpu_gpu_balance, objetivo térmico | Uma sessão, uma política e defaults por queue. performance_state vira preset no aplicativo. |
| `execution_hints` | execution_hint, submit_hint, queue_latency_hint, rótulo emulation_hint | Um modelo de metadados e dois escopos: default de queue e override de submit. |
| `frame_control` | frame_timing, frame_deadline, frame_pacing, low_latency, frame_boost | Fronteiras e metas obrigatórias; assistência de pacing e apresentação opcionais. Boost usa pedido transitório, associado a frame, com limites comuns de performance_hints. |
| `performance_telemetry` | performance_query | Contrato de amostra separado de coleta de contadores GPU. |
| `frequency_control` | gpu_clock | Adiado; controle condicionado a backend e autorização. |
| Vulkan existente | queue_priority | Sem nova extensão QUASAR para prioridade. |

### Vocabulário mínimo

Preferência: `DEFAULT`, `HIGH`, `MAX`. Objetivo energético: `DEFAULT`, `EFFICIENCY`, `SUSTAINED`. Objetivo de execução: `DEFAULT`, `LATENCY`, `THROUGHPUT`. Não usar os mesmos enums para clock, prioridade, energia e urgência.

Presets de interface: POWER_SAVE → DEFAULT + EFFICIENCY; BALANCED → DEFAULT + DEFAULT; PERFORMANCE → HIGH + DEFAULT; MAX → MAX + DEFAULT. HIGH + SUSTAINED é válido: maior desempenho sustentável dentro da política. Os presets não criam estados físicos novos.

Em campos com herança, `INHERIT` significa herdar; `DEFAULT` significa solicitar a política normal do sistema. Não usar zero com ambas as interpretações. Updates substituem o conjunto de campos indicado por `validMask`; os outros permanecem.

As categorias solicitadas devem ser ortogonais:

| Eixo | Valores/contexto |
| --- | --- |
| Tipo de trabalho | GRAPHICS, COMPUTE, TRANSFER ou MIXED, compatível com a queue utilizada. |
| Perfil de recursos | SHADER_HEAVY, MEMORY_HEAVY ou UNKNOWN; flags que podem coexistir. |
| Papel | FRAME_CRITICAL ou BACKGROUND. |
| Padrão | BURST ou CONTINUOUS; duração estimada opcional, em ns. |
| Contexto | EMULATOR, apenas como metadado opcional. |
| Topologia | ASYNC_COMPUTE descreve uso pretendido de queues/dependências; não cria engines ou paralelismo. |

GRAPHICS e FRAME_CRITICAL não são alternativas exclusivas. MEMORY_HEAVY não deve provocar aumento automático de core clock. O Quasar não pode omitir barreiras, reduzir precisão, mudar formatos ou quebrar semântica de shaders porque recebeu um rótulo de emulação.

## 4. Arquitetura mínima e contratos

```mermaid
flowchart TD
    E[Emulador: metas, frames e medidas] --> V[Vulkan + contratos VK_QUASAR]
    V --> P[Quasar: estado, validação e política]
    P --> A[Adaptador Android com ownership da sessão]
    A --> H[ADPF e serviços de energia do Android]
    P --> W[Integração cooperativa com loop e WSI]
    W --> C[Timing Vulkan, Swappy e compositor]
    P --> B[Broker autorizado, opcional]
    B --> D[devfreq e PM QoS]
    P --> U[Adaptador SGPU: somente UAPI validada]
    P --> N[Fallback: hints sem ação material]
    H --> K[Kernel e firmware: limites finais]
    D --> K
    U --> K
    K --> T[Telemetria disponível]
    T --> P
    P --> F[Feedback com origem, validade e restrições]
    F --> E
```

O Vulkan público não deve expor paths sysfs, nomes de governors, registradores, clusters CPU ou parâmetros específicos de uma revisão Xclipse. O adaptador pode ser implementado no runtime Quasar ou numa layer; a decisão depende de quem possui os objetos e o caminho de apresentação.

No Android, o loader/Wrapper pode possuir o WSI acima do ICD. O Quasar não pode encaminhar um `VkSwapchainKHR` pertencente ao Wrapper como se fosse seu objeto. Um vínculo explícito de frame com apresentação exige integração no proprietário correto.

### Sessão, escopos e concorrência

Uma sessão por stream de trabalho pertence a um `VkDevice`; não exige swapchain, permitindo compute e rendering offscreen. Frame IDs são únicos e crescentes dentro da sessão; relatórios podem chegar fora de ordem. Present IDs e frame IDs são identificadores diferentes, vinculados explicitamente quando houver suporte.

Defaults por queue só influenciam trabalho ativo e são copiados ao aceitar cada submit. Alterações posteriores não reclassificam submits já aceitos. Metadados por submit expiram ao concluir ou cancelar seu trabalho. Picos associados a frame expiram na conclusão ou no limite temporal, o que ocorrer antes; pedidos repetidos não prolongam indefinidamente uma reserva.

Haverá limites consultáveis para frames em voo, taxa de hints e duração/cota de pedidos transitórios. Sessões ociosas, aplicação em background, device loss e perda de autorização retiram requisições de recursos. Destruição exige retirar vínculos e completar referências em uso; não manter ponteiros `pNext` do aplicativo após a chamada.

Operações host sobre queue/session precisam de regras de sincronização explícitas. O protótipo segue sincronização externa da queue e da sessão mutável, respeitando uma feature de sincronização interna de queues se habilitada. [Contrato atual de vkQueueSubmit2](https://docs.vulkan.org/refpages/latest/refpages/source/vkQueueSubmit2.html).

### Arbitragem e feedback

Ordem de autoridade: segurança térmica/elétrica e política do sistema → permissões e arbitragem entre clientes → objetivo sustentado/energético da sessão → urgência do frame/submit → defaults de queue. Um override por submit não cancela as restrições superiores.

Queues não recebem domínios de clock privados por causa de um hint. O broker/sistema arbitra recursos físicos compartilhados; o Quasar arbitra pedidos locais sem alegar controle dos demais processos. Limites máximos do sistema prevalecem sobre pisos pedidos pelo aplicativo.

`VK_SUCCESS` em um setter significa que dados válidos foram recebidos; não significa aumento observado de clock, prioridade, FPS ou cumprimento de prazo. O feedback descreve `RECEIVED`, `FORWARDED`, `LIMITED`, `EXPIRED`, `NO_ACTION` ou `UNKNOWN`, com reason flags. `FORWARDED` não significa que o hardware cumpriu a intenção. Efeitos observados aparecem em amostras separadas.

Enumerar extensões, consultar features/properties e habilitar as features usadas. Backend presente, permissão atual e disponibilidade da medida são dimensões distintas. O perfil deve informar ausência de ação material; não anunciar suporte apenas para aumentar a contagem de extensões. A perda do serviço preserva execução Vulkan correta e reporta a perda do efeito de performance.

Habilitar a extensão, sem enviar solicitações, não muda a política. Deadlines vencidos retiram urgência e geram feedback de expiração; não autorizam descartar o trabalho. Uma intenção de performance não substitui fences, semáforos ou requisitos de progresso.

### Três informações temporais diferentes

- **Período:** intervalo desejado entre apresentações, por exemplo 16.666.667 ns para aproximadamente 60 FPS.
- **Orçamento de trabalho:** tempo de produção admitido para o caminho crítico, excluindo espera deliberada de pacing. Não é sempre igual ao período.
- **Deadline:** instante absoluto em um domínio de tempo declarado. Separar deadline de resultado GPU pronto e apresentação desejada; esta última precisa do suporte WSI apropriado.

Não somar durações de CPU/GPU de filas sobrepostas como se fossem fases sequenciais. Total de caminho crítico é medido separadamente, com fronteiras documentadas. Durações GPU não podem ser obtidas pela duração da chamada `vkQueueSubmit2`, por `vkQueuePresentKHR` retornar ou por um marcador host.

Relógios devem ser descobertos e identificados. No Android, converter ao domínio exigido pelo ADPF; para correlacionar timestamps GPU e host, usar calibração quando suportada e propagar erro máximo. `VK_KHR_calibrated_timestamps` oferece consulta entre domínios; não elimina incerteza. [Referência KHR](https://docs.vulkan.org/refpages/latest/refpages/source/VK_KHR_calibrated_timestamps.html).

### Exemplo de política para 16,67 ms

Hipótese ilustrativa: apresentação alvo em T + 16,67 ms, com margem WSI de 2 ms medida/estimada. Deadline de produção em T + 14,67 ms; orçamento de produção de 14,67 ms se o frame começa em T. Essas margens não são constantes universais.

CPU crítica de 5 ms seguida de GPU de 9 ms resulta em produção de 14 ms nesse exemplo serial. Uma medição de 18 ms indica atraso em relação ao orçamento. O Quasar pode sinalizar necessidade de recursos via ADPF e/ou política autorizada; não atribuir automaticamente todo o atraso à GPU. Com CPU de 12 ms e GPU de 4 ms, investigar CPU, tradução/JIT e dependências antes de elevar core clock GPU.

O deadline ajuda a reconhecer o frame que pode se beneficiar de ação breve. A cadência evita iniciar o seguinte cedo demais. O controller usa histórico e histerese, limita mudanças e reduz pedidos quando metas são atendidas; o aplicativo continua responsável por resolver carga insustentável, incluindo resolução interna, trabalho de background ou uma meta permitida pelo jogo. Não reduzir FPS de emulação sem considerar sua relação com simulação/áudio.

Uma política não deve enviar um alvo artificialmente curto para simular HIGH/MAX. Enviar orçamento verdadeiro e medidas reais. Se o backend não possui mecanismo para a preferência abstrata, informar `NO_ACTION` ou limitação.

### Tradução ADPF

ADPF recebe sessões de threads e metas/durações de trabalho. Interfaces disponíveis incluem atualização da duração alvo, preferência de eficiência e relatório com componentes CPU/GPU. Versões mais recentes também possuem features adicionais, que precisam de detecção própria; existência de símbolos e versão de Android não garantem implementação OEM. O relatório de duração não é uma ordem de frequência GPU. [Referência NDK](https://developer.android.com/ndk/reference/group/a-performance-hint).

O adaptador deve registrar somente threads autorizadas da aplicação. O emulador sabe quais threads participam da tradução/JIT e do caminho crítico; essa informação deve ser fornecida por integração Android opcional, mantendo o núcleo Vulkan sem TIDs específicos de plataforma. Se o emulador já possui ADPF, escolher ownership `APPLICATION_MANAGED` e evitar sessões Quasar duplicadas sobre a mesma carga.

Relatório manual e timing automático, quando disponíveis, também precisam de um proprietário por componente. Usar resultados GPU assíncronos sem `vkQueueWaitIdle` por frame. Converter somente campos válidos ao formato Android; ausente é ausente, não uma duração inventada.

### Tradução de execução

| Situação | Intenção | Possível resposta, a validar |
| --- | --- | --- |
| Submit curto necessário à apresentação | LATENCY + FRAME_CRITICAL + frame ID | Reduzir atraso interno evitável e sinalizar urgência, respeitando sincronização e custo de despertar. |
| Submit grande de transcode fora do frame | THROUGHPUT + BACKGROUND + MEMORY_HEAVY | Permitir batching quando semanticamente seguro e evitar competir agressivamente com produção crítica. |
| Compute prolongado | THROUGHPUT + CONTINUOUS + SHADER_HEAVY | Procurar desempenho sustentado dentro da política; sem exigir MAX permanente. |
| Compute assíncrono que produz recurso do frame | COMPUTE + FRAME_CRITICAL + vínculo de frame | Considerar dependências reais e contenção; ASYNC_COMPUTE não garante execução simultânea. |

Nenhum hint antecipa sinalização de semáforos, cria preempção inexistente, altera a ordem exigida pelo Vulkan ou dispensa ownership transfers/barreiras. Trabalho background que produz uma dependência crítica não pode ser adiado de modo a impedir progresso do frame.

### Telemetria

Preferir consultas host de snapshots cacheados; manter profiling pesado separado. `VK_KHR_performance_query` já fornece contadores e pode exigir profiling lock e múltiplas passagens. Não redesenhá-lo para sensores de sistema. [Referência KHR](https://docs.vulkan.org/refpages/latest/refpages/source/VK_KHR_performance_query.html).

| Informação | Contrato recomendado |
| --- | --- |
| Frequência | Hz, domínio identificado, distinção entre pedido, limite permitido, amostra instantânea e média temporal. Não assumir clock único. |
| Utilização | Escopo dispositivo/engine/queue/sessão e janela temporal. Ocupação global não pertence automaticamente ao emulador. |
| Potência | W, escopo GPU/SoC e origem MEDIDA ou ESTIMADA. Não converter bateria total em potência GPU. |
| Temperatura | Unidade explícita e sensor/domain identificado; temperatura de pele/SoC não recebe rótulo GPU. |
| Estado de performance | Preferência recebida e decisão de política separadas de frequência/estado físico observado. |
| Limitação | THERMAL, BATTERY, SYSTEM_POLICY, CONTENTION, PERMISSION ou UNKNOWN, apenas quando há evidência da causa. |
| Throttling | Estado com validade; frequência abaixo da nominal por ociosidade não basta para afirmar throttling. |
| Thermal headroom | Métrica normalizada do Android, distinta de °C e com horizonte de previsão identificado. |

Cada amostra inclui `validMask`, status AVAILABLE/UNAVAILABLE/PERMISSION_DENIED/STALE, timestamp, idade/janela, origem e escopo. Incluir precisão/erro quando conhecidos; não inventar precisão. Campos individuais podem ficar indisponíveis mesmo com a extensão habilitada.

Metas de coleta são consultáveis por métrica. Evitar leitura sysfs/Binder por submit ou temperatura a 60 Hz. Cache, callbacks e coleta em worker respeitam o intervalo suportado pela fonte. A documentação Android registra diferenças entre dispositivos e leituras indisponíveis de thermal headroom. [Thermal API](https://developer.android.com/games/optimize/adpf/thermal).

Restrição de alta resolução e de dados globais reduz canais laterais sobre outros processos. Sem upload automático de telemetria; exportação cabe à aplicação, com consentimento apropriado. O custo do sampler precisa ser medido com ele ligado e desligado.

## 5. Exemplos ilustrativos em C

**Pseudocódigo de desenho de API, não compilável com os headers Vulkan atuais.** Todos os identificadores `QUASAR`, seus `sType` e seus enums abaixo são propostos. Não foram atribuídos valores numéricos. `VkSubmitInfo2`, `VkCommandBufferSubmitInfo`, `vkQueueSubmit2`, `VkResult` e `VkDevice` são Vulkan existentes; o uso das cadeias novas só seria válido após implementação e habilitação da extensão correspondente.

```c
/* Layouts reduzidos, hipotéticos. Validity e enums completos ficam para a spec. */
typedef struct VkPerformanceSessionCreateInfoQUASAR {
    VkStructureType sType;
    const void *pNext;
    VkQuasarPerformancePreferenceQUASAR preference; /* DEFAULT/HIGH/MAX */
    VkQuasarEnergyGoalQUASAR energyGoal;            /* DEFAULT/EFFICIENCY/SUSTAINED */
    VkQuasarBackendOwnershipQUASAR ownership;      /* QUASAR_MANAGED/APPLICATION_MANAGED */
} VkPerformanceSessionCreateInfoQUASAR;

typedef struct VkFrameTargetInfoQUASAR {
    VkStructureType sType;
    const void *pNext;
    uint64_t frameId;
    VkQuasarTimeDomainQUASAR timeDomain;
    VkQuasarFrameTargetFlagsQUASAR validMask;
    uint64_t productionStartNs;
    uint64_t targetPeriodNs;
    uint64_t targetWorkDurationNs;
    uint64_t renderDeadlineNs;       /* Resultado GPU pronto. */
    uint64_t desiredPresentTimeNs;   /* Só com vínculo WSI suportado. */
} VkFrameTargetInfoQUASAR;

typedef struct VkFrameSubmitInfoQUASAR {
    VkStructureType sType;
    const void *pNext;
    VkPerformanceSessionQUASAR session;
    uint64_t frameId;
} VkFrameSubmitInfoQUASAR; /* Proposta de pNext de VkSubmitInfo2. */

typedef struct VkExecutionHintSubmitInfoQUASAR {
    VkStructureType sType;
    const void *pNext;
    VkQuasarExecutionGoalQUASAR goal;
    VkQuasarWorkloadFlagsQUASAR workloadFlags;
    uint64_t estimatedGpuDurationNs; /* Estimativa opcional, não medida. */
} VkExecutionHintSubmitInfoQUASAR;
```

Fluxo hipotético com suporte previamente consultado e features habilitadas:

```c
/* Inicialização: erros tratados; Android bridge registra threads autorizadas. */
VkPerformanceSessionCreateInfoQUASAR sci = {
    .sType = VK_STRUCTURE_TYPE_PERFORMANCE_SESSION_CREATE_INFO_QUASAR,
    .preference = VK_QUASAR_PERFORMANCE_HIGH,
    .energyGoal = VK_QUASAR_ENERGY_SUSTAINED,
    .ownership = VK_QUASAR_OWNERSHIP_QUASAR_MANAGED,
};
VkPerformanceSessionQUASAR session;
CHECK(vkCreatePerformanceSessionQUASAR(device, &sci, NULL, &session));

/* frameId cresce por sessão; T usa um domínio host suportado e alinhamento
 * de apresentação conhecido pelo loop. Margem de 2 ms é só ilustrativa. */
const uint64_t period = 16666667;
VkFrameTargetInfoQUASAR target = {
    .sType = VK_STRUCTURE_TYPE_FRAME_TARGET_INFO_QUASAR,
    .frameId = frameId,
    .timeDomain = VK_QUASAR_TIME_DOMAIN_HOST_MONOTONIC,
    .validMask = VK_QUASAR_FRAME_TARGET_PRODUCTION_BIT |
                 VK_QUASAR_FRAME_TARGET_PERIOD_BIT |
                 VK_QUASAR_FRAME_TARGET_WORK_BUDGET_BIT |
                 VK_QUASAR_FRAME_TARGET_RENDER_DEADLINE_BIT,
    .productionStartNs = T,
    .targetPeriodNs = period,
    .targetWorkDurationNs = period - 2000000,
    .renderDeadlineNs = T + period - 2000000,
};
CHECK(vkSetFrameTargetQUASAR(device, session, &target));

/* executionHints é opcional. Sem sua feature, não encadear este objeto. */
VkExecutionHintSubmitInfoQUASAR exec = {
    .sType = VK_STRUCTURE_TYPE_EXECUTION_HINT_SUBMIT_INFO_QUASAR,
    .goal = VK_QUASAR_EXECUTION_LATENCY,
    .workloadFlags = VK_QUASAR_WORKLOAD_GRAPHICS_BIT |
                     VK_QUASAR_WORKLOAD_FRAME_CRITICAL_BIT,
    .estimatedGpuDurationNs = 9000000,
};
VkFrameSubmitInfoQUASAR frame = {
    .sType = VK_STRUCTURE_TYPE_FRAME_SUBMIT_INFO_QUASAR,
    .pNext = executionHintsEnabled ? &exec : NULL,
    .session = session,
    .frameId = frameId,
};
VkCommandBufferSubmitInfo cb = {
    .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_SUBMIT_INFO,
    .commandBuffer = commandBuffer,
    .deviceMask = 1, /* Exemplo com um único dispositivo físico. */
};
VkSubmitInfo2 submit = {
    .sType = VK_STRUCTURE_TYPE_SUBMIT_INFO_2,
    .pNext = &frame,
    .commandBufferInfoCount = 1,
    .pCommandBufferInfos = &cb,
};
/* Semáforos e demais dependências da aplicação omitidos só para brevidade. */
CHECK(vkQueueSubmit2(queue, 1, &submit, fence));
/* A apresentação continua com Vulkan/WSI usual, corretamente sincronizada. */

/* Mais tarde, após resultados estarem disponíveis, sem espera por frame. */
if (completed_frame_measurements_available(frameId)) { /* Helper da aplicação. */
    VkFrameWorkReportQUASAR report = {
        .sType = VK_STRUCTURE_TYPE_FRAME_WORK_REPORT_QUASAR,
        .frameId = frameId,
        .validMask = VK_QUASAR_REPORT_TOTAL_BIT |
                     VK_QUASAR_REPORT_CPU_BIT |
                     VK_QUASAR_REPORT_GPU_BIT,
        .actualCriticalPathNs = 14000000,
        .actualCpuStageWallNs = 5000000,
        .actualGpuStageWallNs = 9000000,
    }; /* Valores ilustrativos de fases seriais, não fabricados em produção. */
    CHECK(vkReportFrameWorkQUASAR(device, session, &report));
}
```

Medidas ausentes deixam seus bits apagados. O backend valida e converte as medidas para o contrato ADPF disponível. Campos inválidos não são reportados como zero medido. Em compute sem frames, o mesmo modelo de feedback pode usar um identificador de ciclo de trabalho da sessão.

Uma estrutura opcional de pedido transitório teria frame ID, preferência e validade limitada. Uma estrutura de frequência futura teria domínio, piso/teto em Hz, duração da lease e feedback de limites; não incluiria tensão, MMIO ou uma flag para ignorar throttling. Ambas são ideias de contrato, não entrypoints já existentes.

As quatro extensões devem publicar features/properties pelo mecanismo Vulkan usual (`vkGetPhysicalDeviceFeatures2`/`vkGetPhysicalDeviceProperties2`), incluindo filas suportadas, relógios, limites e campos opcionais. Entry points novos seriam resolvidos com `vkGetDeviceProcAddr`. `frame_control` e `execution_hints` dependem do contrato comum de sessão de `performance_hints`; a telemetria física pode funcionar independentemente, com correlação de sessão opcional. Para o primeiro protótipo, usar `VkSubmitInfo2`; oferecer o caminho legado de `VkSubmitInfo` só se houver consumidor necessário.

## 6. MVP recomendado

1. **Especificar e testar ownership e medições.** Refatorar o adaptador ADPF existente para distinguir intervalo de apresentação de trabalho real, metas mutáveis e streams. O fallback inferido permanece identificado como inferência. Nenhuma nova extensão é anunciada antes do contrato e das rotas reais existirem.
2. **`VK_QUASAR_performance_hints`.** DEFAULT/HIGH/MAX, objetivo SUSTAINED/EFFICIENCY, sessão e reset. Priorizar APIs públicas e caminho sem privilégios. Revelar quando uma preferência não possui ação material.
3. **Parte básica de `VK_QUASAR_frame_control`.** IDs, período, orçamento, deadline de produção, associação por submit e relatórios assíncronos. Pacing permanece sob controle do aplicativo/Swappy. Vínculo com apresentação e aconselhamento de início ficam gated.
4. **`VK_QUASAR_performance_telemetry` básica.** Decisões e reasons, duração/validade e estado térmico do sistema quando disponível. Frequência, potência e temperatura GPU não são obrigatórias para completar o MVP.

`execution_hints` entra na etapa seguinte, com um consumidor Eden e pelo menos uma ação justificável medida. Iniciar por LATENCY/THROUGHPUT e FRAME_CRITICAL; ampliar rótulos só com evidência. `frequency_control`, boost mais elaborado e intervenção WSI ficam para fases posteriores.

### Critérios de validação

Um benchmark de FPS médio não basta. Comparar desligado versus ligado com cargas iguais, mesma condição térmica inicial e ordem de execução alternada. Registrar p50/p95/p99 de produção/present, frames atrasados e custo CPU do controller. Medir latência entrada-apresentação somente com marcadores e fronteiras adequados; latência até fótons requer método adicional.

Separar stutter de compilação de shaders, gargalo CPU/JIT, compute e pressão de memória. Aumento de clock não resolve automaticamente esses casos. Incluir sessão longa até regime térmico e medir potência apenas quando a fonte tiver escopo/precisão apropriados. Investigar também interferência entre queues e aplicações quando o backend afeta recurso global.

Testar: ausência/perda de ADPF, mudança de alvo 30/60 FPS, background/resume, recriação de swapchain, duas streams, relatórios atrasados, hints excessivos, deadline expirado, permissão revogada, device loss e fechamento. Validar correção dos semáforos/imagens e ausência de novos waits por frame.

Validar separadamente ICD direto, loader Android e Wrapper. A [documentação local de extensões](vulkan-extensions.md) registra filtragem de nomes/entrypoints e diferenças de WSI; enumeração no ICD não comprova acesso pelo emulador.

## 7. Riscos e mitigação

| Risco | Mitigação recomendada |
| --- | --- |
| Colisão de ABI, nomes e sType | Registrar author tag e números pelo processo Khronos antes de publicar ABI estável; headers/XML/dispatch e validação coerentes. Não inventar números públicos. |
| Loader/layers/Wrapper desconhecem extensões | Testar enumeração, dispatch, feature chains, unwrap e objetos no proprietário correto; fallback quando a rota não suporta. |
| API aceita hints sem ação e produz expectativa falsa | Features e feedback explicitam backend, encaminhamento e ausência de efeito; jamais prometer FPS/deadline. |
| Scheduler não fornece preempção/isolamento | Preservar semântica Vulkan; não afirmar paralelismo pelo número de queues ou por ASYNC_COMPUTE. |
| Disputa entre ADPF, jogo, GOS, governors e brokers | Ownership único por carga/componente e política de arbitragem; sem hacks para desabilitar controles do sistema. |
| Oscilação e boost permanente | Histórico, histerese, cotas, expiração e retirada em ociosidade/background. |
| Efeito global de sysfs e falha de cleanup | Preferir requisições por cliente/lease em broker confiável. Não gravar/restaurar cegamente um valor global que outro cliente possa ter alterado. |
| Escalada de privilégio | Não executar root/su no ICD nem mudar SELinux. Broker valida identidade, domínio, limites e autorização; capability revogável. |
| Métricas imprecisas ou sensores ausentes | Validity por campo, origem/escopo/janela/idade e UNKNOWN; distinguir inferência de medição. |
| Canais laterais e exposição de outras cargas | Restringir resolução e dados globais conforme política; profiling privilegiado separado da telemetria comum. |
| Overhead no hot path | Copiar metadados pequenos; cache e worker para serviços/sensores. Não fazer IPC/sysfs por submit. |
| Portabilidade entre versões Xclipse/Android/kernel | Adaptadores separados, descoberta por capability e fonte/experimento por mecanismo. Evitar inferir UAPI a partir de RDNA. |
| Manutenção de uma extensão por conceito | Quatro contratos, features opcionais com dependências explícitas, sem setters redundantes ou enums misturando dimensões. |

Vulkan possui procedimentos para autores de extensões e suporte de validação. Uma extensão privada pode ser prototipada, mas um nome QUASAR e headers locais não constituem registro nem ratificação. [Layers & Extensions](https://docs.vulkan.org/spec/latest/appendices/extensions.html), [Extending Vulkan](https://docs.vulkan.org/spec/latest/chapters/extensions.html).

## 8. Fronteira entre hints portáveis e implementação Xclipse

| Recurso | Candidato a contrato portátil | Parte específica/condicionada |
| --- | --- | --- |
| HIGH/MAX | Preferência abstrata e revogável. | Tradução para serviços, governor, QoS ou nenhuma ação. |
| SUSTAINED/EFFICIENCY | Objetivo energético/sustentado. | Modelo térmico e orçamento real do produto. |
| LATENCY/THROUGHPUT | Objetivo de execução por submit. | Scheduler, batching admissível, despertar e preempção disponível. |
| Frames e deadlines | IDs, relógios declarados, orçamento e urgência. | Integração WSI, compositor e capacidade de timing. |
| CPU/GPU/UNKNOWN | Feedback com validade e medidas documentadas. | ADPF e integração de threads/surfaces no Android. |
| Telemetria | Formato, validade, unidade, origem e escopo. | Sensores, permissões, counters e precisão do dispositivo. |
| Frequência específica | Pode haver envelope opcional em Hz, mas não é requisito de portabilidade. | Domínios/OPPs, PM QoS, devfreq, UAPI e política OEM. |

**Controle direto de frequência é específico do backend, não intrinsecamente exclusivo do Xclipse.** Devfreq atende diferentes dispositivos Linux. O que é específico da 940/MAGELLAN são a tabela e os domínios realmente disponíveis, os mecanismos SGPU, as regras do kernel/firmware e a autorização no produto instalado.

Caso se desenvolva `frequency_control`, limitar a estados/OPPs admitidos, piso/teto autorizados e lease curta. Pedido, limites aprovados e frequência observada ficam separados. Teto térmico/sistema prevalece mesmo diante de piso incompatível; retornar limitação. Não garantir frequência fixa em toda a execução. O aplicativo comum pode ter apenas os hints portáveis enquanto uma ferramenta autorizada possui a capability de frequência.

O contrato público usa Hz. Conversões de unidades de sysfs/PM QoS ficam no adaptador e precisam de validação por interface; nunca presumir que todos os nós usam a mesma unidade.

Padronizar um vocabulário não padroniza o desempenho. A implementação Xclipse deve provar cada tradução no hardware alvo; o aplicativo continua funcionando corretamente quando a preferência é limitada, expira ou não produz ação.
