# VK_QUASAR: SDK privado experimental, ABI v1

As quatro extensões estão implementadas neste candidato para Xclipse 940.
O [pacote](../../packages/quasar940-adrenotools/quasar4-experimental/README.md)
foi compilado para Android arm64/API 34 e testado diretamente como ICD no
[SM-S926B](../../data/devices/SM-S926B/2026-10-12-quasar4/README.md).
Não há registro Khronos, aprovação de padronização ou teste CTS dessas extensões.
Os `sType` em `0x7fff0000` e os números locais do XML são valores privados;
podem colidir com outras implementações. Use exatamente este header com este
driver. A versão experimental não constitui promessa de ABI estável.

| Extensão | Implementação neste MVP | Limite observado |
| --- | --- | --- |
| `VK_QUASAR_performance_hints` | Sessões, DEFAULT/HIGH/MAX, objetivo energético, ownership, default por queue; orçamento de trabalho encaminhado ao ADPF | HIGH/MAX são intenções registradas; não forçam clock, prioridade ou um boost determinado |
| `VK_QUASAR_execution_hints` | Defaults por queue e metadados por submit: LATENCY/THROUGHPUT, perfil, estimativa de GPU | Estimativa participa do conselho de pacing; não altera scheduler, prioridade, batching ou preempção |
| `VK_QUASAR_frame_control` | IDs, período, início, orçamento, deadline de renderização, relatórios CPU/GPU e conselho de início | Não controla WSI, present mode, VSYNC, scanout ou latência de apresentação |
| `VK_QUASAR_performance_telemetry` | Decisões, motivos, contadores, relatórios do aplicativo e status térmico Android | Frequência, utilização, potência e temperatura física da GPU permanecem inválidas |

Um emulador precisa integrar as chamadas para fornecer metas e medidas.
Instalar o ZIP por si só não faz o Eden usar essas informações. A integração
no Eden ainda não foi verificada. Em [teste posterior no Winlator 7.1.4x-cmod](../../data/devices/SM-S926B/2026-10-12-quasar4-wrapper/README.md),
o ICD direto anunciou as quatro com opt-in, mas o Wrapper instalado anunciou
zero mesmo com opt-in. Esse Wrapper precisa integrar a API privada; alterar
somente a variável de ambiente não resolve essa rota.

A [integração corrigida do Winlator](../../packages/quasar940-adrenotools/quasar4-winlator-fix/LEIA-ME.md)
inclui o Wrapper e o par Wine PE/Unix. As quatro foram enumeradas e as dez
chamadas privadas passaram em programa Windows ARM64EC dentro do contêiner;
a lista existente foi preservada. O driver é distribuído em ZIP AdrenoTools
separado, contendo somente `meta.json` e `vulkan.quasar.so`.

## Arquitetura e ativação

```text
Emulador: intenção + IDs + medições reais
             |
Vulkan: quatro extensões privadas / feature negotiation / QueueSubmit2
             |
Quasar: validação, limites, snapshots de submit, política, feedback
             |
Worker Android: ADPF público e status térmico, símbolos opcionais
             |
Android / kernel / firmware: decisões finais de energia e desempenho
```

Devfreq e interfaces específicas SGPU são possíveis backends futuros;
este candidato não escreve em sysfs, não usa uma HAL privada e não implementa
controle direto de frequência. O contrato de intenção e relatórios é separável
do backend; os TIDs e o status térmico Android são detalhes de plataforma.

Antes de criar a instância, o processo deve definir
`RADV_QUASAR_EXPERIMENTAL_EXTENSIONS=1`. Alternativa para testes Android:
propriedade `debug.radv_quasar_extensions=1`, quando o sistema permitir.
Uma variável de ambiente explícita tem precedência sobre a propriedade.
Sem opt-in, as quatro extensões e features não são anunciadas.
O gate adicional exige Xclipse 940, sem inferir suporte a outras Xclipses.

O [pacote combinado com RGB8/P010](../../packages/quasar940-adrenotools/quasar4-compat-20261012/LEIA-ME.md)
ativa a descoberta por padrão no Xclipse 940, inclusive na consulta direta
do menu Winlator. Os overrides explícitos continuam válidos. Essa diferença
pertence ao novo perfil; o candidato original acima mantém seu opt-in.

Copie [vulkan_quasar.h](vulkan_quasar.h) para `include/vulkan/` do SDK usado
pela aplicação e inclua `<vulkan/vulkan_quasar.h>` depois do header Vulkan.
Prefira `VK_NO_PROTOTYPES` e carregue os comandos via
`vkGetDeviceProcAddr`. O probe usa os headers da árvore Mesa preparada.
Não associe nomes de comandos privados a símbolos de um loader que não os conhece.

Enumere extensões, consulte as quatro estruturas de features e
`VkPhysicalDeviceQuasarPropertiesQUASAR` antes de criar o device.
Habilite extensões e features explicitamente. Execução e frames dependem de
`quasarPerformanceHints`; conselho de pacing depende de `quasarFrameControl`.
Telemetria pode funcionar sozinha para os contadores do device/status térmico.

## Contrato de sessões e submits

`VkQuasarSessionIdQUASAR` é um token numérico opaco local ao device, não um
novo handle Vulkan registrado. Zero só é válido na consulta de telemetria
agregada. IDs de sessão não são reutilizados durante a vida do device.
Limites consultáveis: 16 sessões/device, 64 slots de frame/sessão, 8
TIDs/sessão e durações positivas de até 2 s. Zero significa estimativa
desconhecida em `estimatedGpuDurationNs`.

`VkPerformanceSessionAndroidInfoQUASAR` opcional em `pNext` informa TIDs
pertencentes ao processo. Sem essa estrutura, usa-se a thread chamadora.
TIDs duplicados são rejeitados. Duas sessões Quasar-managed no mesmo device
não podem controlar a mesma thread. A aplicação deve manter essas threads
vivas e coordenar sessões entre devices ou outros controladores de desempenho.

`QUASAR_MANAGED` solicita que o worker use ADPF. `APPLICATION_MANAGED`
mantém metadados e retorna `NO_ACTION` com motivo explícito; não cria uma
segunda sessão ADPF. Quando o primeiro job explícito chega ao worker, o
controlador ADPF inferido legado é desativado, inclusive no modo application-managed.
Ele volta a ser elegível em um novo ciclo de vida do device.

A preferência da queue começa em INHERIT e resolve para a preferência da
sessão associada ao submit. Overrides de execução por submit substituem
o default da queue. O MVP aceita `VkFrameSubmitInfoQUASAR` e
`VkExecutionHintSubmitInfoQUASAR` somente no `pNext` de `VkSubmitInfo2`.
Quando ambas existem, seus IDs de sessão devem coincidir. ASYNC_COMPUTE é
uma descrição: não move comandos entre queues. EMULATOR também é uma descrição,
sem identificação automática do executável ou alteração de shaders.

Os metadados são copiados antes da submissão; somente chamadas concluídas
com sucesso registram contadores. O worker não guarda ponteiros fornecidos
pela aplicação e não faz chamadas ADPF dentro do caminho de submit.
Continuam aplicáveis as regras Vulkan de sincronização externa das queues
e de vida útil do device. API privada inválida retorna
`VK_ERROR_VALIDATION_FAILED_EXT`; falta de feature retorna
`VK_ERROR_FEATURE_NOT_PRESENT`; limite retorna `VK_ERROR_TOO_MANY_OBJECTS`.

## Frames, duração e pacing

IDs de frame são positivos e crescentes por sessão. Cada frame precisa de
início de produção e orçamento válidos. O domínio de tempo é
`VK_TIME_DOMAIN_CLOCK_MONOTONIC_KHR`, obtido no Android com
`clock_gettime(CLOCK_MONOTONIC)`. Deadline é de renderização, sem garantia
de apresentação. Registre um target antes dos submits correspondentes.

Relate uma vez após medir o trabalho, ou cancele para liberar metadados.
Cancelamento não cancela GPU work e não substitui fences/semaphores.
O relatório exige duração total real do caminho crítico. Durações CPU/GPU
são opcionais, cada uma limitada à duração total; podem se sobrepor.
CPU 12 ms e GPU 9 ms podem formar um caminho crítico de 14 ms.
Não reporte espera deliberada por pacing como trabalho útil da GPU.
Um flag de validade ausente significa desconhecido, não uma medida zero.

Para período de 16.666.667 ns, o orçamento útil pode ser menor, por exemplo
12.000.000 ns. Este orçamento é o alvo ADPF; o período não é convertido
automaticamente em trabalho. O conselho usa deadline menos a duração crítica
mais recente, ou o orçamento inicial. A estimativa GPU do frame funciona
como piso da estimativa, sem somar durações sobrepostas. O aplicativo decide
quando iniciar; não há sleeps ocultos no submit. `lowLatency` ou objetivo
LATENCY sinalizam a intenção no conselho, sem assegurar latência de scanout.

Exemplo C ilustrativo da API **privada implementada aqui**, não de Vulkan
padronizado. Omitidos: criação/negociação do device, carregamento dos PFNs,
recursos, medição de CPU/GPU, tratamento de erros e sincronização de conclusão.
Os identificadores `pfn*` são ponteiros dos tipos `PFN_vk*QUASAR` do header.

```c
VkPerformanceSessionCreateInfoQUASAR create = {
    .sType = VK_STRUCTURE_TYPE_PERFORMANCE_SESSION_CREATE_INFO_QUASAR,
    .preference = VK_QUASAR_PERFORMANCE_HIGH,
    .energyGoal = VK_QUASAR_ENERGY_SUSTAINED,
    .ownership = VK_QUASAR_OWNERSHIP_QUASAR_MANAGED,
    .targetWorkDurationNs = 12000000,
};
VkQuasarSessionIdQUASAR session;
VkResult result = pfnCreateSession(device, &create, &session);
/* Conferir result antes de usar session. */

VkFrameTargetInfoQUASAR target = {
    .sType = VK_STRUCTURE_TYPE_FRAME_TARGET_INFO_QUASAR,
    .frameId = nextFrameId++,
    .timeDomain = VK_TIME_DOMAIN_CLOCK_MONOTONIC_KHR,
    .validMask = VK_QUASAR_FRAME_TARGET_PRODUCTION_BIT |
                 VK_QUASAR_FRAME_TARGET_PERIOD_BIT |
                 VK_QUASAR_FRAME_TARGET_WORK_BUDGET_BIT |
                 VK_QUASAR_FRAME_TARGET_RENDER_DEADLINE_BIT,
    .productionStartNs = productionStartMonotonicNs,
    .targetPeriodNs = 16666667,
    .targetWorkDurationNs = 12000000,
    .renderDeadlineNs = desiredRenderDeadlineMonotonicNs,
    .lowLatency = VK_TRUE,
};
result = pfnSetFrameTarget(device, session, &target);

VkExecutionHintSubmitInfoQUASAR execution = {
    .sType = VK_STRUCTURE_TYPE_EXECUTION_HINT_SUBMIT_INFO_QUASAR,
    .sessionId = session,
    .goal = VK_QUASAR_EXECUTION_LATENCY,
    .workloadFlags = VK_QUASAR_WORKLOAD_GRAPHICS_BIT |
                     VK_QUASAR_WORKLOAD_EMULATOR_BIT |
                     VK_QUASAR_WORKLOAD_FRAME_CRITICAL_BIT,
    .estimatedGpuDurationNs = estimatedGpuNs, /* 0 se desconhecido */
};
VkFrameSubmitInfoQUASAR frame = {
    .sType = VK_STRUCTURE_TYPE_FRAME_SUBMIT_INFO_QUASAR,
    .pNext = &execution,
    .sessionId = session,
    .frameId = target.frameId,
};
/* submit já possui comandos e sincronização preparados pela aplicação. */
submit.pNext = &frame;
result = vkQueueSubmit2(queue, 1, &submit, completionFence);

/* Após observar conclusão e medir, sem bloquear cada submit para telemetria: */
VkFrameWorkReportQUASAR report = {
    .sType = VK_STRUCTURE_TYPE_FRAME_WORK_REPORT_QUASAR,
    .frameId = target.frameId,
    .validMask = VK_QUASAR_REPORT_TOTAL_BIT |
                 VK_QUASAR_REPORT_CPU_BIT | VK_QUASAR_REPORT_GPU_BIT,
    .actualCriticalPathNs = measuredCriticalPathNs,
    .actualCpuStageWallNs = measuredCpuStageNs,
    .actualGpuStageWallNs = measuredGpuStageNs,
};
result = pfnReportFrameWork(device, session, &report);
```

O [probe completo](../tools/vk-quasar-hints-probe.c) exercita negociação,
PFNs, lifecycle e readback real da GPU.

## Feedback, sensores e backend

`VK_SUCCESS` confirma aceitação/validação local. Consulte telemetria depois
para saber o resultado assíncrono: RECEIVED, FORWARDED, NO_ACTION, LIMITED ou
EXPIRED. FORWARDED significa retorno bem-sucedido da API de plataforma;
não significa frequência atingida, FPS melhor ou deadline cumprido.
`PARTIAL_BACKEND` acompanha ADPF porque HIGH/MAX, SUSTAINED e os hints de
scheduler não têm tradução garantida nesse backend. EFFICIENCY usa a função
pública de preferência energética quando presente. Ausência de símbolos,
serviço indisponível ou permissão negada geram motivos explícitos.

Relatórios pendentes podem ser substituídos por um mais recente; o contador
de coalescência torna isso observável. Feedback antigo não sobrescreve um
pedido novo. Inatividade de 2 s retira a sessão nativa; destruir o device
encerra o worker e fecha seus recursos. O teardown preserva o mapeamento de
`libandroid` para destrutores TLS do Android/Binder.

Cada componente possui máscara de validade e timestamp: consulta, política,
backend, relatório e térmico. Os tempos CPU/GPU e bottleneck são fornecidos
pelo aplicativo, sem atribuição a sensores físicos. `expiredDeadlineCount`
conta submits observados após o deadline; não mede frames perdidos no display.
`systemThermalStatus` é severidade térmica do sistema Android amostrada a
aproximadamente 1 Hz, não temperatura GPU nem prova de throttling.
Campos físicos reservados retornam sem validade, mesmo com valor numérico zero.
Toda autoridade sobre limites térmicos, bateria e DVFS permanece no sistema.

## Reprodução

Use os [patches e perfil separado](../radv-integration/magellan-quasar-hints/README.md),
o [teste de política](../tests/test_quasar_policy.c), o probe e o
[runner limitado](../scripts/run-quasar-hints-device.sh).
Prioridade de manutenção: validar integração real do emulador/loader e
medir frame time/FPS/energia antes de acrescentar backends privilegiados.
