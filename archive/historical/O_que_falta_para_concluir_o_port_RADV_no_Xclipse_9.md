# O que falta para concluir o port RADV no Xclipse 940

## Documento de lacunas, plano de bring-up, dependências e critérios de aceite

**Projeto analisado:** `radv.zip` em conjunto com `RadvLogs.zip` e o material do `Xclipse-Open-Project-main`.

**Estado avaliado:** scaffold de investigação e backend preliminar; ainda não é um port funcional do RADV.

**Objetivo deste documento:** registrar, de forma operacional e verificável, tudo o que falta entre o estado atual — carregamento de `libdrm_sgpu.so`, sondagem de símbolos e perfil do Xclipse 940 — e um driver capaz de inicializar Vulkan, alocar/mapear memória, submeter comandos, executar shaders e integrar-se ao Eden/Android.

> **Conclusão curta:** o trabalho crítico ainda não é “ligar o ACO”. Antes disso, é necessário provar o caminho `device → BO → VA/VM → CS → fence` no SGPU. Enquanto essa cadeia não funcionar fora do RADV, qualquer resultado visual no Eden permanece inconclusivo.

---

## 1. Escopo e base da análise

A análise foi feita cruzando três conjuntos de material:

| Fonte | Papel na análise |
|---|---|
| `radv.zip` | Scaffold atual, backend C, probes, documentação UAPI, roadmap e ferramentas de investigação. |
| `RadvLogs.zip` | Evidências coletadas no dispositivo, falhas observadas, hipóteses de BO import, informações de DMA heap, ABI e histórico de execução. |
| `Xclipse-Open-Project-main` | Documentação complementar sobre Android, kernel/DRM, loader, compilador, ISA, manifests, validação e caminhos de integração. |

Os caminhos citados neste documento são relativos ao conteúdo desses pacotes. Quando um item é classificado como **comprovado**, ele está sustentado por uma execução ou evidência registrada nos logs. Quando é classificado como **indicado**, há símbolos, documentação, strings ou estrutura compatível, mas ainda não há execução end-to-end. Quando é classificado como **hipótese**, a ideia ainda precisa de experimento.

### 1.1 Convenção de estados

| Estado | Significado |
|---|---|
| **Comprovado** | Foi executado no dispositivo e o resultado foi registrado. |
| **Parcial** | Existe código funcional, mas somente uma parte do comportamento foi validada. |
| **Indicado** | A ABI, os símbolos ou a documentação sugerem compatibilidade, sem prova de execução. |
| **Ausente** | Não há implementação correspondente no pacote atual. |
| **Hipótese** | Há uma explicação plausível, mas faltam dados para escolhê-la entre alternativas. |
| **Bloqueador** | Sem resolver esse item, os estágios seguintes não têm valor diagnóstico confiável. |

---

## 2. Estado atual real

O pacote `radv.zip` contém aproximadamente um scaffold pequeno, composto por backend, perfil, probes, ferramentas e documentação. O arquivo `src/sgpu_backend.c` atualmente:

1. abre o render node;
2. tenta carregar `/vendor/lib64/libdrm_sgpu.so` ou `libdrm_sgpu.so`;
3. resolve dinamicamente alguns símbolos;
4. verifica a existência de símbolos da superfície `amdgpu_*` e `sgpu_*`;
5. retorna informações básicas para o probe.

Isso é útil para descoberta, mas não constitui ainda uma camada DRM funcional. O backend não realiza, de forma integrada, alocação de BO, importação/exportação PRIME, reserva de VA, mapeamento de BO, submissão de IB/PM4, sincronização ou execução de um trabalho na GPU.

O teste automatizado existente em `tests/test_profile.c` valida apenas o perfil estático do Xclipse 940. Ele verifica vendor ID, device ID, número de CUs, wavefront e seleção do perfil. Não abre `/dev/dri/renderD128`, não carrega a biblioteca real do dispositivo e não exercita qualquer ioctl.

O script `scripts/build.sh` depende do Meson. No ambiente usado para esta análise, o executável `meson` não estava disponível. Portanto, além das lacunas de runtime, é necessário tornar a reprodução do build determinística.

### 2.1 O que já está comprovado pelos logs anteriores

| Item | Estado | Observação |
|---|---|---|
| Existência de `/dev/dri/renderD128` | Comprovado | O render node SGPU está presente. |
| Carregamento do driver Vulkan Samsung stock | Comprovado | O teste anterior no Eden não prova que RADV foi carregado. |
| `libdrm_sgpu.so` no dispositivo | Comprovado | A biblioteca exporta uma superfície fortemente semelhante à família AMDGPU, além de símbolos SGPU. |
| Device init/query/context via caminho preliminar | Comprovado | O probe standalone alcançou essa etapa. |
| Alocação via DMA heap | Comprovado | A alocação de heap funciona em algum caminho. |
| Importação de BO | Falhou | O caminho atual retornou `-1`; o `errno` e o ioctl causador ainda precisam ser capturados de forma conclusiva. |
| Heap dedicado `gpu_buffer` | Comprovado | Foi encontrado heap com carveout, secure, `protection_id=9` e alinhamento de 64 KiB. |
| VA/VM efetivo | Não comprovado | Há símbolos e funções aparentes, mas nenhum map/unmap end-to-end foi demonstrado. |
| Command submission | Não executado | Ainda não existe prova de CS submit no caminho RADV/SGPU. |
| Shader executado pelo RADV | Não comprovado | Não há prova de que um shader compilado pelo RADV/ACO tenha alcançado a GPU. |
| RADV carregado pelo Eden | Não comprovado | O teste visual histórico usou o driver Samsung stock. |

---

## 3. Bloqueadores imediatos

### 3.1 Bloqueador A — transformar o backend em uma camada DRM funcional

O backend atual mede presença de símbolos, mas não possui objetos de runtime suficientemente ricos para representar o estado de um device. É necessário criar estruturas explícitas para:

- device e render node;
- conexão com `libdrm_sgpu.so`;
- contexto DRM/SGPU;
- tabela de funções resolvidas;
- propriedades retornadas pelo kernel;
- BOs nativos e importados;
- ranges de VA;
- contextos de command submission;
- syncobjs/fences;
- informações de erro, incluindo `errno`, retorno bruto e ioctl envolvido.

A tabela dinâmica não deve resolver somente dois ou três símbolos. Ela precisa distinguir funções obrigatórias, funções opcionais e extensões SGPU. Cada função deve ter uma verificação de assinatura compatível com os headers realmente usados pelo dispositivo. Nomes parecidos com AMD não são suficientes para garantir que estruturas, flags e semântica sejam idênticos.

**Critério de conclusão:** um probe consegue abrir o render node, inicializar a biblioteca, consultar informações do device e imprimir uma tabela de capacidades com retorno bruto, versão, flags e presença de cada operação obrigatória.

### 3.2 Bloqueador B — resolver o modelo de memória e BO import

Este é o bloqueador mais importante registrado nos logs. O `amdgpu_bo_import` retornou `-1`, mas ainda não está comprovado qual etapa falhou. Existem várias hipóteses concorrentes:

| Hipótese | Como verificar | Resultado esperado |
|---|---|---|
| Exporter do DMA-BUF incompatível | Comparar FD criado pelo heap com FD criado pelo caminho stock/gralloc. | Identificar se o PRIME aceita o exporter. |
| Heap incorreto | Testar `system`, `system-uncached` e `system-secure-gpu_buffer`. | Descobrir qual classe é aceita pelo SGPU. |
| Metadata obrigatória | Criar BO com metadata/tiling/DCC e comparar com BO genérico. | Verificar se o ioctl rejeita BO sem metadata. |
| Tamanho ou alinhamento incorreto | Repetir com tamanhos múltiplos de 64 KiB e páginas maiores. | Separar erro de layout de erro de ABI. |
| Extensão SGPU necessária | Reproduzir o caminho com `sgpu_bo_alloc` e `sgpu_bo_import`. | Determinar se a função AMD genérica é insuficiente. |
| Erro mascarado | Capturar `errno`, `strace`, ioctl e logs do kernel. | Obter a causa real, não apenas `-1`. |
| Restrição de processo/namespace | Repetir no mesmo namespace e permissões do driver stock. | Verificar se o FD é válido para aquele processo. |
| Cache sync obrigatório | Fazer sync antes/depois da importação e map. | Detectar requisito de coerência não documentado. |

O teste a implementar deve ser um programa independente do RADV, por exemplo `sgpu_bringup_memory`, capaz de executar uma matriz controlada. Para cada combinação de heap, tamanho, alinhamento e método de importação, ele deve registrar:

```text
heap_name
allocation_size
requested_alignment
returned_fd
prime_import_result
native_import_result
errno_after_failure
kernel_ioctl_or_strace_summary
bo_handle
bo_alloc_size
bo_metadata
cache_sync_result
cleanup_result
```

O programa deve falhar de forma informativa. Retornar apenas `-1` não é suficiente.

**Critério de conclusão:** pelo menos um BO é criado ou importado com sucesso, o handle é consultável, o tamanho real é conhecido, o objeto pode ser liberado sem vazamento e a mesma sequência pode ser repetida várias vezes.

### 3.3 Bloqueador C — implementar VA/VM real

A existência de `amdgpu_bo_va_op`, `amdgpu_va_range_alloc` e funções semelhantes na biblioteca comprova apenas a superfície de API. Ainda falta provar a semântica no SGPU.

A implementação deve:

1. criar ou importar um BO válido;
2. reservar um range virtual com alinhamento conservador;
3. mapear o BO no range;
4. consultar ou registrar o endereço virtual obtido;
5. verificar erro e `errno` em cada etapa;
6. fazer unmap;
7. liberar o range;
8. liberar o BO;
9. repetir o ciclo para detectar estados persistentes ou vazamentos.

O primeiro teste deve usar um BO pequeno, mas não menor que o alinhamento exigido. O endereço virtual não deve ser escolhido arbitrariamente. Deve ser retornado pelo alocador de VA ou por uma faixa conhecida como válida pelo backend.

**Critério de conclusão:** o ciclo alloc → map → query → unmap → free funciona de forma repetível e não gera fault de IOMMU/SMMU.

### 3.4 Bloqueador D — command submission

Nenhum port RADV pode ser considerado funcional antes de executar ao menos um command submission validado por fence. Este estágio depende de:

- contexto SGPU válido;
- engine/IP correto;
- BO ou IB válido;
- endereço virtual acessível pelo GPU;
- estrutura de BO list correta;
- formato de IB correto;
- pacote PM4 aceito pelo firmware;
- flags de privilégio corretas;
- mecanismo de sincronização funcional;
- fence ou syncobj observável;
- coleta de GPU fault em caso de falha.

A primeira submissão deve ser mínima e não destrutiva. Não deve escrever em memória arbitrária nem executar shader complexo. O objetivo inicial é comprovar aceitação do job pelo scheduler/firmware e retorno de uma fence.

O pacote atual possui documentação sobre CS, mas não implementa esse caminho no backend. É necessário escrever um `sgpu_bringup_cs` separado do RADV. Ele deve aceitar um modo de simulação/validação estrutural e um modo real no dispositivo.

**Critério de conclusão:** um job mínimo é aceito, uma fence é criada e sinalizada, não há GPU reset, fault de IOMMU, hang ou corrupção observável, e o processo consegue limpar contexto, BO e syncobj.

---

## 4. Lacunas de integração com o RADV

### 4.1 Falta integrar uma árvore real do Mesa/RADV

O `radv.zip` não contém a árvore completa do Mesa nem um patch aplicável sobre uma versão específica do RADV. A documentação descreve a intenção de adaptar o winsys, mas ainda falta escolher uma base concreta:

- commit/tag exato do Mesa;
- versão de LLVM/ACO compatível;
- versão do Vulkan headers;
- versão do loader Vulkan;
- toolchain Android/NDK;
- ABI de `libdrm_sgpu.so` do aparelho;
- estratégia de build para host e Android.

Sem fixar a versão-base, qualquer patch no `radv_amdgpu_winsys` ficará difícil de reproduzir. O port deve declarar explicitamente o commit do Mesa e carregar um patchset versionado.

### 4.2 Falta definir o limite do fork

Há duas estratégias possíveis:

| Estratégia | Vantagem | Risco |
|---|---|---|
| Adaptar o winsys AMD existente | Reutiliza grande parte da arquitetura do RADV. | Pode pressupor semântica AMD que o SGPU não mantém. |
| Criar um winsys SGPU separado | Isola diferenças de ABI e metadata. | Exige mais código e pode duplicar lógica. |

A decisão recomendada é manter o RADV e o backend SGPU separados por uma camada de compatibilidade, com um winsys SGPU derivado do fluxo AMD, mas sem alterar prematuramente o compilador. A camada deve concentrar diferenças de BO, VM, CS, sync e metadata.

### 4.3 Falta implementar o device lifecycle Vulkan

Ainda não há prova de um caminho RADV completo para:

```text
vkCreateInstance
→ enumerar ICD RADV
→ vkEnumeratePhysicalDevices
→ consultar propriedades
→ consultar features
→ consultar filas
→ vkCreateDevice
→ obter queue
→ criar command pool/buffer
→ criar memória Vulkan
```

O `tools/vk_exec_props.c` carrega funções Vulkan para análise de propriedades de execução, mas isso não equivale a uma implementação RADV nova. Ele é uma ferramenta de diagnóstico contra um driver que já exista.

O primeiro marco Vulkan deve ser um device sem WSI, com uma fila de compute ou graphics que consiga criar recursos básicos. Swapchain, Android surface e jogo devem ficar para depois.

---

## 5. Memória Vulkan, cache e metadata

A memória do Xclipse/SGPU aparenta possuir regras que não podem ser tratadas como uma simples cópia do modelo de memória AMD de desktop. Os logs apontam heaps dedicados, carveout seguro, `protection_id=9`, alinhamento de 64 KiB e possível ausência de coerência automática.

É necessário implementar e validar:

1. seleção de heap Vulkan compatível com `system`, `system-uncached` e heap GPU dedicado;
2. flags de memória visível pelo host e coerente;
3. cache flush/invalidate;
4. `AMDGPU_GEM_OP_CACHESYNC` ou equivalente SGPU, se necessário;
5. metadata de tiling;
6. DCC ou mecanismo equivalente;
7. layouts de imagem;
8. compressão e descompressão;
9. import/export de dma-buf;
10. compatibilidade com gralloc;
11. alinhamento de imagem, buffer e page table;
12. proteção/secure flags exigidas pelo kernel.

Não se deve habilitar DCC ou compressão por padrão apenas porque há referências a metadata no driver stock. O primeiro caminho deve usar recursos lineares e não comprimidos. Depois que o caminho linear funcionar, cada otimização pode ser habilitada isoladamente.

**Critério de conclusão:** buffers lineares podem ser criados, mapeados e usados por um shader simples; as escritas feitas pelo GPU são visíveis para o CPU após a sequência correta de sincronização.

---

## 6. Command processor, PM4 e engines

Ainda falta determinar o contrato exato entre o command stream produzido pelo RADV e o firmware/driver SGPU. A presença de símbolos `cs_submit` não prova que um IB PM4 AMD padrão será aceito.

A investigação precisa estabelecer:

- quais engines existem;
- quais ring types estão habilitados;
- qual engine suporta graphics, compute, DMA e copy;
- formato de IB;
- tamanho e alinhamento de IB;
- endereço esperado pelo firmware;
- necessidade de BO list explícita;
- pacotes obrigatórios de preamble;
- contexto e prioridade;
- bits de privilégio;
- sequência de cache flush;
- mecanismo de fence;
- comportamento em caso de job inválido.

O teste deve começar com um comando seguro e conhecido. Não se deve iniciar com um draw complexo, shader de jogo ou pipeline de renderização. O primeiro objetivo é distinguir:

1. rejeição do ioctl;
2. aceitação do ioctl e rejeição do IB;
3. aceitação do IB e falha de execução;
4. execução correta com fence.

Cada categoria exige instrumentação diferente.

---

## 7. ISA, ACO e compilação de shaders

A documentação do pacote investiga referências GFX10/GFX10.1, register tables e material Samsung/PAL-like, mas a compatibilidade ISA ainda não está provada. Não é seguro escolher um alvo ACO apenas por strings como `GFX10`, `VANGOGH` ou nomes de família encontrados em binários.

Antes de alterar ACO, faltam:

- identificar a ISA efetiva do Xclipse 940;
- obter um shader conhecido do driver stock, se legalmente e tecnicamente possível;
- separar código de shader de metadata de pipeline;
- determinar wavefront real;
- confirmar número e organização de CUs;
- identificar instruções suportadas;
- confirmar formato de descriptor e resource binding;
- confirmar register programming;
- determinar se o firmware aceita PM4 AMD padrão;
- executar um shader mínimo compilado de forma controlada;
- comparar resultado observado com o esperado.

A sequência correta é produzir primeiro um compute shader trivial, como escrita de um valor conhecido em um buffer linear. Depois devem ser adicionados leitura, barreira, múltiplos workgroups, recursos e, só então, um pipeline gráfico.

**Critério de conclusão:** o shader compilado pelo caminho escolhido escreve um valor conhecido em memória e a leitura pelo CPU confirma o resultado, com sincronização correta e sem depender do driver stock.

---

## 8. Android, loader e Eden

Este é um segundo projeto dentro do projeto. Mesmo que o RADV execute corretamente em um probe standalone, isso não prova que o Eden o carregará.

Faltam:

1. manifest ICD correto;
2. nome e localização da biblioteca esperada pelo loader;
3. namespace/linker configuration;
4. dependências permitidas no processo Eden;
5. compatibilidade com o Android loader;
6. seleção explícita do driver;
7. identificação do driver efetivamente carregado;
8. exposição de `driverName`, `driverID`, vendor e device ID;
9. integração com gralloc;
10. importação de buffers produzidos pelo Android;
11. fences nativas Android;
12. criação de swapchain;
13. tratamento de formatos e layouts de superfície;
14. DCC/metadata na superfície;
15. prova de que o Eden não caiu silenciosamente no driver Samsung stock.

O critério mínimo de prova deve combinar logs do processo, caminho real da biblioteca carregada e enumeração Vulkan. Um jogo renderizando corretamente não é prova suficiente se o processo carregou `vulkan.samsung.so`.

**Critério de conclusão:** ao iniciar o Eden, há evidência inequívoca de que a biblioteca RADV própria foi carregada, o `driverName` corresponde ao RADV portado e uma aplicação Vulkan simples cria uma superfície e apresenta um frame.

---

## 9. Testes que faltam

O conjunto atual de testes é insuficiente para detectar regressões no port. Deve ser criado um plano em camadas.

### 9.1 Testes unitários host-only

Esses testes não precisam do aparelho e devem ser executáveis em qualquer máquina:

- seleção do perfil;
- validação de flags;
- cálculo de alinhamento;
- serialização de metadata;
- construção de BO descriptors;
- construção de estruturas de VA;
- construção de pacotes de CS;
- tratamento de retornos negativos;
- classificação de `errno`;
- limpeza em caminhos de erro;
- carregamento de símbolos obrigatórios/opcionais.

### 9.2 Testes device-only sem Vulkan

No aparelho:

- abrir/fechar render node;
- carregar `libdrm_sgpu.so`;
- query de GPU;
- criar/destruir contexto;
- alocar BO em cada heap;
- importar/exportar PRIME;
- consultar metadata;
- reservar VA;
- mapear/desmapear BO;
- criar/destruir syncobj;
- submeter job mínimo;
- esperar fence;
- provocar falha controlada sem travar o sistema.

### 9.3 Testes Vulkan sem WSI

- criar instance RADV;
- enumerar physical device;
- consultar propriedades e features;
- criar device;
- criar queue;
- criar command pool/buffer;
- criar buffer linear;
- alocar memória;
- fazer upload;
- executar compute trivial;
- ler o resultado;
- validar barriers e cache sync.

### 9.4 Testes WSI/Android

- carregar ICD pelo loader real;
- criar surface;
- criar swapchain;
- adquirir imagem;
- apresentar imagem;
- sinalizar e esperar fences Android;
- testar formatos de gralloc;
- testar rotação e resolução;
- validar recuperação após resize;
- executar uma aplicação de referência antes de testar jogos.

---

## 10. Build e reprodução

O pacote precisa de um sistema de build reproduzível para host e Android. O estado atual depende de Meson, mas não fixa:

- versão do Meson;
- versão do Ninja;
- compilador;
- sysroot;
- NDK;
- headers Vulkan;
- headers DRM/SGPU;
- localização de `libdrm_sgpu.so`;
- arquitetura alvo;
- flags de hardening;
- rpath ou namespace Android;
- processo de instalação do ICD.

É necessário adicionar:

```text
BUILDING.md
```

com instruções para:

1. build host-only;
2. cross-build arm64;
3. build contra headers fornecidos pelo aparelho;
4. empacotamento da biblioteca;
5. instalação temporária via adb;
6. coleta de logs;
7. reversão da instalação;
8. execução dos testes;
9. limpeza de artefatos.

Também deve existir um script que imprima versões e hashes do ambiente antes do build. Sem isso, uma diferença de toolchain pode ser confundida com uma diferença de ABI.

---

## 11. Observabilidade e segurança durante o bring-up

O bring-up de GPU tem risco de hang, reset, corrupção de memória e perda de estabilidade. A instrumentação deve ser implementada antes de experimentar PM4.

Cada execução deve registrar:

- timestamp;
- versão do kernel;
- versão do firmware SGPU;
- versão/hash de `libdrm_sgpu.so`;
- render node;
- processo e UID;
- permissões;
- heap utilizado;
- parâmetros do BO;
- handle;
- VA;
- engine;
- tamanho do IB;
- retorno bruto;
- `errno`;
- fence/syncobj;
- dmesg antes/depois;
- resultado da limpeza.

Os testes devem possuir limites de tempo e um mecanismo para abortar jobs. Não se deve executar CS experimental dentro de um jogo ou no processo principal do Eden. O correto é começar em um probe standalone, com um único BO e um único job.

---

## 12. Ordem de implementação recomendada

### Fase 0 — Reprodutibilidade

**Entregáveis:** build host e arm64, documentação de toolchain, versão fixa do Mesa e inventário da ABI.

**Aceite:** qualquer colaborador consegue reconstruir o probe e gerar o mesmo artefato a partir do mesmo commit.

### Fase 1 — Backend de device

**Entregáveis:** tabela de símbolos, init/query/context, tratamento de erro e logs estruturados.

**Aceite:** device init/query/context repetível no render node.

### Fase 2 — Memória e BO

**Entregáveis:** matriz de DMA heaps, alocação nativa, PRIME import/export, metadata básica.

**Aceite:** pelo menos um BO válido e repetível em cada caminho suportado.

### Fase 3 — VA/VM

**Entregáveis:** range allocator, map/unmap, query e limpeza.

**Aceite:** BO mapeado sem fault e removido sem vazamento.

### Fase 4 — Sync e CS mínimo

**Entregáveis:** contexto, IB seguro, submit, fence, timeout e diagnóstico.

**Aceite:** job mínimo concluído sem reset/fault.

### Fase 5 — Compute trivial

**Entregáveis:** pipeline mínimo, buffer linear e shader que escreve valor conhecido.

**Aceite:** resultado correto lido pelo CPU.

### Fase 6 — Integração RADV

**Entregáveis:** winsys SGPU ligado ao RADV, device Vulkan sem WSI.

**Aceite:** aplicação Vulkan de teste cria device e executa compute.

### Fase 7 — Gráficos e WSI

**Entregáveis:** render pass/pipeline gráfico, ICD, gralloc, swapchain e fences Android.

**Aceite:** frame apresentado por RADV comprovadamente carregado.

### Fase 8 — Eden e aplicações reais

**Entregáveis:** seleção persistente do ICD, compatibilidade com namespaces, validação em aplicação controlada e depois jogos.

**Aceite:** logs provam RADV ativo e a aplicação apresenta frames sem fallback silencioso.

---

## 13. Checklist de implementação

### Backend e ABI

- [ ] Fixar a versão/hash de `libdrm_sgpu.so`.
- [ ] Fixar headers e structs reais do SGPU.
- [ ] Criar tabela completa de símbolos.
- [ ] Marcar funções obrigatórias e opcionais.
- [ ] Registrar retorno bruto e `errno`.
- [ ] Registrar ioctl ou operação correspondente.
- [ ] Implementar cleanup em todos os caminhos de erro.
- [ ] Testar carregamento em namespace Android real.

### BO e memória

- [ ] Testar todos os DMA heaps relevantes.
- [ ] Descobrir alinhamento mínimo por classe.
- [ ] Reproduzir import PRIME direto.
- [ ] Comparar BO stock e BO experimental.
- [ ] Capturar metadata.
- [ ] Implementar cache sync.
- [ ] Testar buffers lineares antes de imagens.
- [ ] Testar import/export repetido.

### VA/VM

- [ ] Criar range allocator.
- [ ] Implementar map.
- [ ] Implementar unmap.
- [ ] Consultar endereço e tamanho reais.
- [ ] Testar alinhamento de 64 KiB.
- [ ] Confirmar ausência de fault SMMU.
- [ ] Testar múltiplos BOs.

### CS e sincronização

- [ ] Identificar engines.
- [ ] Identificar ring types.
- [ ] Confirmar formato do IB.
- [ ] Criar contexto.
- [ ] Criar BO list.
- [ ] Criar fence/syncobj.
- [ ] Submeter job mínimo.
- [ ] Esperar fence com timeout.
- [ ] Coletar dmesg e scheduler.
- [ ] Implementar recuperação segura após erro.

### RADV

- [ ] Fixar commit Mesa.
- [ ] Criar camada winsys SGPU.
- [ ] Adaptar device query.
- [ ] Adaptar memory heaps.
- [ ] Adaptar BO.
- [ ] Adaptar VA.
- [ ] Adaptar CS.
- [ ] Adaptar sync.
- [ ] Adaptar metadata.
- [ ] Adicionar testes Vulkan sem WSI.
- [ ] Evitar alterar ACO antes do primeiro compute funcional.

### ISA/ACO

- [ ] Confirmar ISA real.
- [ ] Confirmar wavefront.
- [ ] Confirmar descriptors.
- [ ] Confirmar registers.
- [ ] Confirmar instruções mínimas.
- [ ] Compilar shader trivial.
- [ ] Executar shader trivial.
- [ ] Validar leitura de resultado.
- [ ] Só então ampliar cobertura de shaders.

### Android/Eden

- [ ] Criar manifest ICD.
- [ ] Validar loader.
- [ ] Validar namespaces.
- [ ] Confirmar biblioteca carregada.
- [ ] Confirmar `driverName`/`driverID`.
- [ ] Integrar gralloc.
- [ ] Integrar dma-buf.
- [ ] Integrar fences.
- [ ] Criar swapchain.
- [ ] Validar apresentação.
- [ ] Testar Eden com RADV comprovadamente ativo.

---

## 14. O que não deve ser feito ainda

Não se deve começar por alterar o alvo GFX do ACO, forçar uma string de GPU, copiar PM4 do driver stock sem entender o contrato, habilitar DCC, testar diretamente em jogos ou interpretar qualquer frame do Eden como prova do RADV.

Essas ações podem produzir falsos positivos ou faults difíceis de diagnosticar. O correto é manter a progressão monotônica: cada camada deve ser demonstrada antes de habilitar a seguinte.

> **Regra operacional:** não avançar para ISA/ACO enquanto `BO → VA → CS → fence` não funcionar em um probe standalone controlado.

---

## 15. Definição de “port funcional”

O projeto só deve ser considerado funcional quando todos os critérios abaixo forem atendidos:

1. O build é reproduzível para a versão de Mesa escolhida.
2. O loader seleciona o ICD RADV esperado.
3. O RADV identifica o Xclipse 940 sem usar o driver Samsung stock.
4. A camada SGPU cria/importa BOs válidos.
5. O RADV mapeia BOs em VA/VM.
6. Um command submission é aceito e finalizado por fence.
7. Um shader mínimo executa e produz resultado verificável.
8. O modelo de cache e sincronização é correto.
9. Um device Vulkan funciona sem WSI.
10. Uma superfície Android pode ser criada e apresentada.
11. O Eden carrega inequivocamente o RADV.
12. Os testes repetidos não produzem GPU fault, reset ou vazamento.
13. A implementação é documentada com limitações conhecidas.

Até que esses itens sejam satisfeitos, a descrição tecnicamente correta é **“scaffold RADV/SGPU com investigação de ABI e bring-up inicial”**, não “RADV portado”.

---

## 16. Referências locais

- `radv.zip/README.md`
- `radv.zip/docs/ROADMAP.md`
- `radv.zip/docs/DESIGN.md`
- `radv.zip/docs/SGPU_UAPI.md`
- `radv.zip/docs/EVIDENCE.md`
- `radv.zip/src/sgpu_backend.c`
- `radv.zip/include/sgpu_backend.h`
- `radv.zip/tests/test_profile.c`
- `radv.zip/tools/xclipse-sgpu-probe.c`
- `radv.zip/tools/sgpu_raw_probe.c`
- `RadvLogs/30_ANALYSIS/01_DEVICE_AND_HARDWARE.txt`
- `RadvLogs/30_ANALYSIS/04_LIBDRM_SGPU_ABI.txt`
- `RadvLogs/30_ANALYSIS/05_RADV_ARCHITECTURE.txt`
- `RadvLogs/30_ANALYSIS/06_MEMORY_MODEL_ANALYSIS.txt`
- `RadvLogs/40_BRINGUP/01_BO_IMPORT_HYPOTHESES.txt`
- `RadvLogs/40_BRINGUP/02_VA_VM_BRINGUP.txt`
- `RadvLogs/40_BRINGUP/03_CS_SUBMIT_BRINGUP.txt`
- `RadvLogs/50_ANDROID_EDEN/01_EDEN_INTEGRATION.txt`
- `RadvLogs/70_TIMELINE_LOGS/03_NEXT_STEPS.txt`
- `RadvLogs/70_TIMELINE_LOGS/08_RISK_REGISTER.txt`

## 17. Resumo executivo final

O pacote atual já responde à pergunta “a ABI SGPU parece suficientemente próxima para justificar uma investigação RADV?”. A resposta é sim. Ele ainda não responde à pergunta mais importante: “o SGPU aceita o fluxo de memória, VM, comandos e shaders produzido pelo RADV?”.

Para responder, falta implementar e demonstrar um bring-up independente, com instrumentação forte, nesta ordem:

```text
device/query/context
→ BO alloc/import/export
→ VA range/map/unmap
→ context/sync
→ CS submit
→ fence
→ compute shader trivial
→ Vulkan device
→ WSI/swapchain
→ Eden
```

O item mais urgente é transformar o erro de BO import em uma falha explicável e reproduzível. Depois disso, o primeiro grande marco é um `sgpu_bringup` que complete `BO → VA → CS → fence`. Esse marco definirá se o projeto é apenas uma compatibilidade nominal de símbolos ou uma base real para o RADV.
