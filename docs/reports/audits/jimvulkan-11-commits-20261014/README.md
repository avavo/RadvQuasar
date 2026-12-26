# Revisão dos 11 commits posteriores ao import do JimVulkan

Revisão de fonte em 14/10/2026. **Há mudanças aproveitáveis, principalmente o fallback de operações wave64, a política de buffers Android GPU-only e alternativas para reduzir memória BC.** Parte importante das correções recentes já tem equivalente no Quasar. Nenhuma mudança de produção foi aplicada nesta auditoria; a entrega permanece v0.3.1.

O intervalo revisado é [`b14b877` → `e4b202e`](https://github.com/JimVulkan/radv-xclipse/compare/b14b8774b8b139a6f11f0948e499ab8cef663d14...e4b202ed06e1cf0170d436e01b0ff633036de7d6): 11 commits, sendo dois só de README, dois de atualização Mesa com mudanças adicionais e sete de funcionalidade/correções. O número 11 descreve a referência importada originalmente; não mede correções faltantes no driver atual.

## Referência local e alcance

- Perfil: [`magellan-quasar4-own-residual`](../../../../quasar/radv-integration/magellan-quasar4-own-residual/profile.json), SHA-256 `dc4c3f6ca4f728869bd808659cd87184cfc29f10eaa80842d70aeabb14aa979d`.
- Base Mesa: `e1f3f372c4a661cd0e71a0cdafc4d469d56ecf35`, de 19/09/2026, versão nominal 26.3.0-devel.
- Conferidos os 156 itens do manifest de fonte, incluindo ausências deliberadas, e os 65 inputs externos, sem alterações.
- Inventariadas as 400 entradas de arquivos modificados ao longo dos 11 commits, contando novamente arquivos alterados em mais de um commit. As três páginas da atualização `0b22e72` foram incluídas: 221 arquivos.
- Metadados completos, patches disponíveis e contagens de linhas conferidos em [inventory.json](public/inventory.json). O GitHub omitiu o patch gerado de `vk.xml`; os arquivos completos dos snapshots fixados permitiram gerar [a comparação integral](generated-registry-0b22e72.diff).
- [source-evidence.json](public/source-evidence.json) registra trechos, linhas e hashes da fonte atual. As classificações abaixo resultam da leitura do comportamento; correspondência textual automática serve apenas para localizar diferenças.

Esta é uma auditoria de fonte. Ela não prova ganho de FPS, ocorrência de defeito no SM-S926B nem correção em jogos. Não houve execução GPU adicional nesta rodada. Os testes anteriores da v0.3.1 conservam seu escopo original; eles não substituem os novos testes propostos aqui.

## Cada um dos 11 commits

| Commit | O que mudou | Relação com o Quasar atual / decisão |
|---|---|---|
| [`21d8aad`](https://github.com/JimVulkan/radv-xclipse/commit/21d8aad0e5dbf3be1f1f18ac31353eb61cdcfab3) | Mesa 26.2.3; leitura de RADV_DEBUG, RADV_PERFTEST e RADV_EXPERIMENTAL por propriedades Android. | O Quasar usa outra base oficial 26.3-devel e tem módulo próprio de opções com fallback para propriedades. A atualização inteira não deve ser reaplicada. Nem todas as diferenças Mesa podem ser consideradas presentes só pelo número da versão. |
| [`d58ca5e`](https://github.com/JimVulkan/radv-xclipse/commit/d58ca5ea0fac1f42ead0473a32ce3ef8cb0d74b6) | Desabilita partial NSA para o decoder do 920; instrumenta layouts/alinhamento de vertex input. | A restrição NSA não está transplantada. A comparação anterior do 940 já encontrou textureGrad/offset corretos antes dessa alteração; testar antes de generalizar o workaround do 920. A instrumentação é uma ideia útil para capturar layouts reais de jogos, mas não substitui os diagnósticos próprios por padrão. |
| [`56c6729`](https://github.com/JimVulkan/radv-xclipse/commit/56c6729b26480fbf99306ed02b144753555e227c) | Consolida 530, DCC, corrige CB_COLOR_VIEW com dupla remarcação, mapa SH/PGM_HI, materialização de syncobj, profiler e integração de build. | O Quasar já emite CB_COLOR_VIEW pelo endereço lógico antes do remapeamento e possui mapas/políticas próprios e `quasar_sync_prepare_export`. DCC e inicialização 940 seguem decisões próprias. Profiler completo por render pass é uma possível evolução; o namespace do handle-table libdrm é integração de build, sem ganho demonstrado para o binário atual. |
| [`5e7f0c2`](https://github.com/JimVulkan/radv-xclipse/commit/5e7f0c29bb9a5416471ba995dab9a21537823fc1) | Corrige frase de GPUs suportadas no README. | Sem alteração executável. |
| [`0b22e72`](https://github.com/JimVulkan/radv-xclipse/commit/0b22e724f8cbb91e554378002881331732d5215a) | Atualização 26.3-devel; mistura mudanças AMD/NIR/SPIR-V, build, BVH, gralloc e outros componentes. | É uma atualização grande de snapshot, não uma correção isolada. Dos 221 arquivos tocados, 72 arquivos finais são idênticos ao blob da base Mesa oficial usada pelo Quasar; 149 diferem ou estão ausentes nessa base. Isso não significa 149 correções faltantes. Há diferenças já adaptadas no Quasar e mudanças que removem código da nossa base. Separar mudanças upstream por assunto e origem antes de atualizar a base. |
| [`4334a71`](https://github.com/JimVulkan/radv-xclipse/commit/4334a7113d32a25074ba879cbb73e1d3f56ce80f) | BC5 → EAC com alias e leitura direta do upload; DCC em RTs pequenos; fill-clear experimental; profiler e gralloc. | Alternativas de armazenamento/upload merecem um protótipo próprio. O padrão atual preserva o bloco BC original e decodifica BC4–BC7; ASTC permanece opt-in. Fill-clear e DCC para RT pequeno dependem de ensaios específicos, sem ganho presumido na 940. |
| [`a541db3`](https://github.com/JimVulkan/radv-xclipse/commit/a541db3351a497635f417734bd8af70cf1ce0f54) | Liga alias BC5 por padrão. | Não adotar esse default: o próprio código/documentação informa que a cópia de volta como BC5 passa a devolver EAC, perdendo a representação original. O benefício de memória precisa ser separado dessa mudança observável. |
| [`313870e`](https://github.com/JimVulkan/radv-xclipse/commit/313870eb1230c7ae65e25694538a02b282128e20) | RT do 920: NSA da interseção, offsets global/scratch de 12 bits, init scratch; BVH wave32; pacing para UI sem vsync. | Há divergências atuais em limite de offset, agrupamento NSA e construção BVH wave64. São candidatas a sondas 940, não provas de defeito nesse modelo. Pacing é explicitamente condicionado ao 920 e às características do scheduler desse kernel; não portar para a 940 por analogia. |
| [`05b3092`](https://github.com/JimVulkan/radv-xclipse/commit/05b3092fcc9040852a8bff20d19dd8bbed31a1c7) | Suporte 940; scratch por hardware na 530/940; fallback wave64 sem permlane64; bloqueio CP DMA prefetch; relatórios de hang. | Identidade, scratch graphics/compute e bloqueio do prefetch já têm equivalente específico da 940. **O fallback geral de shuffle/rotate wave64 está ausente:** o Quasar ainda seleciona os caminhos GFX11 com permlane64. É a prioridade de compatibilidade desta revisão. |
| [`cd63891`](https://github.com/JimVulkan/radv-xclipse/commit/cd638916b56796bc13883040ec54a359a1d86986) | Ponteiros de tesselação HS/GS, streamout híbrido, swizzle de buffers, extent de cópias BC, carriers SNORM/BC7 sRGB e gralloc linear. | Ponteiros HS/GS, seleção NGG/streamout da 940, dst_extent e views BC7 com interpretação sRGB já têm equivalentes nossos. Restam candidatos de memória BC e política gralloc GPU-only. Swizzle do caminho legacy precisa ser separado do NGG usado por padrão na 940. O ajuste de ordem no helper NGG merece reprodução específica, conforme a ressalva abaixo. |
| [`e4b202e`](https://github.com/JimVulkan/radv-xclipse/commit/e4b202ed06e1cf0170d436e01b0ff633036de7d6) | Documenta switch do alias BC7. | Sem alteração executável. |

## O que vale aproveitar primeiro

### 1. Operações wave64 entre as duas metades — prioridade alta de validação

No `emit_bpermute` atual, wave64 com ISA GFX11 entra no caminho `p_bpermute_permlane`. Em `emit_rotate_by_constant`, rotação de 32 posições num grupo de 64 usa `v_permlane64_b32`. Não há uma capacidade própria impedindo essas escolhas no núcleo híbrido. A existência do pseudo `p_bpermute_readlane` em outro fallback não significa que ele seja escolhido aqui.

O commit `05b3092` adiciona uma capacidade negativa e escolhe a sequência baseada em readlane, além de impedir a rotação direta. O autor relata valores zero ao atravessar a metade da wave e inclui a correção para 530/940. Isso torna a alteração relevante para a 940, mas o relato externo não é um resultado medido no nosso SM-S926B.

Adaptação recomendada: estender o contrato próprio `quasar_isa_policy.h` com a capacidade de permutação entre metades e fazer o ACO escolher o fallback por essa capacidade. Manter uma política explícita para outras GPUs e incorporar a decisão à identidade do cache. O trabalho aproveita a restrição identificada e a infraestrutura ACO, com integração própria; não seria uma implementação clean room.

Validação necessária: forçar subgroup 64 e conferir todos os lanes com shuffle de índice variável, XOR 32, up/down cruzando 31↔32 e rotate 32, com máscaras de lanes ativos. Conferir no assembly que o opcode evitado não aparece e comparar saída com CPU e driver de referência. Repetir wave32 como controle. O teste de matriz cooperativa wave64 já existente não garante cobertura desses caminhos.

### 2. Android: buffers GPU-only e layouts — prioridade alta de compatibilidade

O commit `cd63891` força uso CPU raro em Samsung para obter layout linear em swapchains e AHBs exportados. O Quasar atual faz isso quando o contrato da imagem exige linearidade/compressão desabilitada; a consulta comum de uso gralloc da swapchain não acrescenta esses bits em geral. A leitura e validação próprias do handle Samsung resolvem outro problema: interpretar o layout recebido.

Aproveitar a ideia como política própria condicionada ao fabricante, ao layout suportado e ao recurso. **Não copiar o acréscimo incondicional de flags CPU:** o Quasar oferece memória protegida e recursos protegidos precisam conservar suas restrições. Um buffer importado de outro produtor também não muda de layout só porque a política de novas alocações mudou.

Validação necessária: comparar o layout realmente alocado com e sem CPU usage, renderizar/amostrar/importar/exportar imagens e conferir os pixels por consumidor Android/stock. Incluir AHB GPU-only, swapchain, BGRA/RGBA, P010 quando aplicável, e controles protegidos. Os testes anteriores em BufferQueue não certificam todos os layouts GPU-only externos.

### 3. Memória BC4/BC5/BC7 — prioridade de otimização experimental

Os commits `4334a71`/`cd63891` introduzem ou ampliam carriers comprimidos EAC/BC3, inclusive SNORM e BC7 sRGB, e uploads que leem diretamente o buffer de origem. O Quasar usa R8/RG8/RGBA8/F16 por padrão, com opções ASTC já existentes. Há potencial de diminuir armazenamento e trabalho de upload em alguns caminhos.

Separar três decisões: formato interno comprimido, leitura direta do upload e alias que sobrescreve os blocos originais. O último tem mudança observável documentada. BC7 → BC3 e a recompressão para EAC também precisam de avaliação de erro, filtragem e qualidade; não prometer saída idêntica ao caminho de decodificação atual.

Um protótipo próprio deve preservar o contrato de cópias e views ou ficar claramente restrito a um modo experimental. Conferir UNORM/SNORM/sRGB, views mutáveis, endpoints/seletores variados, mips/camadas, cópia para buffer, cópia entre imagens, reuploads e diferentes filas. Medir memória efetivamente alocada, tempos GPU e imagem; nenhuma dessas melhorias foi medida nesta rodada.

O BC4 UNORM citado na conversa com o Jim merece uma distinção: **BC4 no alpha de BC3 já aparece no import original `b14b877`**, conforme [radv_formats.c](https://github.com/JimVulkan/radv-xclipse/blob/b14b8774b8b139a6f11f0948e499ab8cef663d14/src/amd/vulkan/radv_formats.c). Não é novidade desses 11 commits. O comentário informa swizzle R←A e até 2 LSB de diferença; isso é informação do autor, não uma medição desta auditoria. Esse truque específico não atende BC4 SNORM.

Na [auditoria Minimal](../../../investigations/jimvulkan-minimal-audit-20261014.md), o shader antigo BC4→BC3 estava presente no binário sem ser escolhido pelo roteamento R8 e foi removido como código sem uso. O perfil atual continua selecionando R8_UNORM/R8_SNORM em `quasar_bc_format.h`. Uma implementação nova do truque exigiria roteamento, empacotamento, formato da view e swizzle coerentes; recuperar apenas o shader não a integra.

Para BC4 UNORM especificamente, R8 de 16 texels ocupa 16 bytes de dados, e um bloco BC3 de 4×4 também ocupa 16 bytes, antes de alinhamentos e planos adicionais. Portanto, a mudança não reduz por si só o payload desse plano; seu interesse é mudar o trabalho de preparação/decodificação e medir o resultado. Essa conta usa as definições de [R8 e BC3 na especificação Vulkan](https://docs.vulkan.org/refpages/latest/refpages/source/VkFormat.html). Os potenciais ganhos de memória de outros carriers BC não devem ser atribuídos automaticamente a esse caso.

A suspeita da conversa sobre command buffer continua sem causa demonstrada para as manchas do jogo. O decoder próprio usa helpers meta que salvam pipeline, descritores e push constants, e sinaliza flush/invalidação depois do upload; há testes anteriores de cópia, mips e estado. Isso confirma a existência das proteções, sem certificar toda sequência de comandos de um jogo. O registro textual sobre ACK da 920 também não comprova a mesma causa na 940.

### 4. RT, offsets e streamout legacy — sondas antes de alterar

O builder BVH atual fixa subgroup 64. O limite de offset global/scratch do ACO continua sendo o de GFX11 (`-4096..4095`), enquanto o Jim restringe a `-2048..2047` no núcleo híbrido. A mudança de NSA para interseção BVH também está vinculada ao decoder observado no 920. Medir separadamente no 940, com acessos próximos das fronteiras e comparação de hits/misses de RT, antes de assumir a mesma limitação.

O descritor de ring atual usa `.swizzle_enable = swizzle_enable`, e os acessos swizzled do ACO seguem o guard GFX11 para IDXEN. O Jim altera o bit do descritor e evita IDXEN para o caminho legacy. A 940 usa o caminho NGG/streamout GFX11 por uma flag própria; não tratar automaticamente essa diferença legacy como falha no caminho padrão. Precisa de um caso que de fato percorra os acessos alterados.

## O que já está coberto e o que não importar automaticamente

- **Scratch da 940:** `radv_queue.c` já escolhe emissão GFX11 para graphics e escreve COMPUTE_DISPATCH_SCRATCH_BASE_LO/HI para compute no branch híbrido. A ausência do nome `hw_scratch_base` não é ausência do comportamento.
- **Tesselação:** `radv_emit_graphics_shader_pointers` já seleciona o branch `gfx11_ge` e escreve os ponteiros em PGM_LO_HS/GS. A seleção NGG e os guards principais de streamout também usam essa flag da 940.
- **Prefetch:** o helper CP DMA não tem o guard do Jim, mas o único chamador ativo de shader prefetch tem `radv_xclipse_prefetch`, desligado por padrão na 940. O wrapper adicional de CP DMA não tem outros chamadores de produção encontrados nesta fonte. Não classificar ausência textual do guard inferior como falha atual.
- **Cópia BC:** o decoder próprio já recebe `dst_extent` convertido, incluindo cópias entre formatos comprimidos e não comprimidos.
- **Cor de views BC7:** a fonte já conserva o formato originalmente solicitado e escolhe UNORM/sRGB para backing RGBA8 e ASTC. O ajuste recente do Jim para BC3 não é uma correção ausente do nosso backing atual.
- **Syncobj:** a política própria já tenta materialização por disponibilidade e faz fallback de capacidade não suportada, com deadline. O profiler próprio já mede submissão/esperas/pipelines; instrumentação adicional pode ser avaliada por custo e utilidade.
- **VOPD/delay:** o contrato de ISA e os guards já são próprios. O default atual permite `s_delay_alu`, diferentemente do Jim; é uma escolha Quasar documentada e testada sinteticamente na [Throughput 2](../../../../quasar/radv-integration/magellan-quasar4-throughput2/README.md). Comparar em jogos quando necessário; não apresentar esses defaults como idênticos.
- **Pacing do 920:** deixá-lo restrito ao modelo/kernel medido. Não há evidência nesta auditoria de que melhore responsividade ou desempenho da 940.
- **Fill-clear / DCC pequeno:** são experimentos de renderização e cache, exigindo cenários próprios. A remoção anterior de caminhos não usados não é motivo para reativá-los indiscriminadamente.

Uma ressalva adicional: o commit `cd63891` muda a ordem de índices em `ngg_gs_out_prim_all_vtxptr`. Na fonte atual, o único chamador desse helper é `ngg_gs_cull_primitive`; a emissão normal já usa um helper que considera o provoking vertex. Para triângulos ímpares, a mudança de convenção produz permutações cíclicas com a mesma orientação. Não basta ler o comentário do patch para concluir que isso corrige a ordem do streamout no Quasar; seria necessário demonstrar um resultado observável diferente.

## Conferência dos rebases e reprodução

Os dois snapshots de atualização foram obtidos do codeload oficial do repositório e fixados por SHA-256 em [rebase-snapshots.json](public/rebase-snapshots.json). A comparação de blobs em [upstream-rebase-comparison.json](public/upstream-rebase-comparison.json) usa a árvore Git da base oficial, não a versão nominal: 8/56 arquivos finais de `21d8aad` e 72/221 de `0b22e72` são idênticos à base. As demais diferenças misturam versão upstream, port, build e mudanças já adaptadas. Não há afirmação de que todos os hunks upstream restantes tenham sido substituídos no Quasar.

O script [review.py](review.py) lê os JSONs preservados da API, confere todas as páginas/estatísticas/patches disponíveis e os manifests locais, e compara os snapshots. Ele não modifica fonte, perfil ou binário. Os patches `.diff` reconstruídos para navegação não constituem uma série pronta para aplicação. Os arquivos de origem mantêm seus avisos e licenças; esta auditoria não altera atribuição.

```powershell
python reports/audits/jimvulkan-11-commits-20261014/review.py `
  --source "$env:TEMP/quasar-external-refs/mesa263-quasar4-own-raster-20261014"
```

Em outra máquina, obter os snapshots das URLs do [manifest versionado](public/rebase-downloads.json) e passar `--snapshot-directory DIRETORIO_DOS_ARQUIVOS`; os hashes devem continuar iguais. O arquivo bruto local `rebase-snapshots.json` não é necessário nesse caso. [source-identity.json](public/source-identity.json) registra PASS para a identidade da fonte e a completude do inventário. **Ainda não há nova implementação, build ou validação GPU dos candidatos.**
