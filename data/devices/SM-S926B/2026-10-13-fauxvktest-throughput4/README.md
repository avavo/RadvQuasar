# FauxVkTest e Quasar Compat 5 — 13/10/2026

## O que foi reproduzido e corrigido no aparelho

O relatório fornecido identifica a Throughput 4 pelo SHA-256
`f43ca4e29654a4e2460c9ebf9dc4abc1f4d8faaef39b09a6c419664b476de7ab`.
A comparação mostra uma regressão real de apresentação. A mesma tela e o
mesmo modo Mailbox não justificam descartar os resultados lentos.

- **Oclusão:** a versão anterior devolvia `VK_NOT_READY` depois do fence,
  com os quatro pares de contadores de render backend ainda zerados.
  O stock passou nos 40 casos da sonda. A correção inicializa
  `PIXEL_PIPE_STAT_CONTROL` no preâmbulo do 940 e usa
  `PIXEL_PIPE_STAT_DUMP`, preservando o caminho de outros chips.
  Passaram 40 casos de contagem, incluindo zero, 1.024, 2.048 e 4.096
  amostras, e a cópia com WAIT no mesmo command buffer, com guardas intactas.
- **Faux real:** a candidata parcial passou em **30 bits de recurso + 21
  verificações de núcleo**, totalizando 51/51. A falha de oclusão sumiu.
  Os 64 bits sem teste continuam classificados como `untested`.
- **Apresentação:** o runtime Vulkan ainda esperava a conclusão do fence
  antes de exportá-lo. A correção espera sua materialização usando
  `WAIT_AVAILABLE`, com prazo finito e recusa de exportação após erro.
  Só uma operação indisponível permite voltar à espera conservadora.
  As janelas do teste real passaram de 48 FPS para aproximadamente
  96–127 FPS em trechos das cenas leves. Não foi recolhido o JSON final
  dessa comparação antes da desconexão. Não é uma medição do Ghost.
- **Contadores de falha:** GHG_S=1 e GTO_S=1 já existiam antes das sondas;
  ficaram inalterados nos testes realizados. Não afirmar que estavam zerados.

O binário dessa validação parcial é
`4ecb9e5eea45bddb085d4b92f3f0623bb9b729533bc431a1b26f68c777d4a0a6`.
Ele não contém todas as ampliações preparadas posteriormente sem ADB.

## Velocidade e imagem

| Cena | Stock fornecido | Throughput 4 fornecida | Leitura correta |
|---|---:|---:|---|
| OIT | 10,437 ms | cerca de 20,84 ms | Regressão; apresentação serializada reproduzida |
| Subpasses | 6,002 ms | cerca de 20,86 ms | Regressão; não atribuir apenas à tela |
| Pipeline barriers | 6,041 ms | cerca de 20,80 ms | Regressão; espera de apresentação encontrada |
| Compute N-body | 9,593 ms | 10,906 ms | Cerca de 14% mais tempo por frame nessa rodada |
| HDR 4K | 38,532 ms | 24,060 ms | Menor tempo, com variação entre rodadas |

Os tempos do stock acima vieram das imagens enviadas, não de um JSON stock
completo. Algumas cenas têm grande variação, portanto não concluir ganhos
gerais a partir de uma única rodada.

O trace da cena Pipeline Barriers registrou médias de cerca de **10,98 ms
em AcquireNextImageKHR** e **6,33 ms em QueuePresentKHR**. A instrumentação
do driver não media todas essas esperas do loader; seu rótulo `APP CPU`
não demonstra sozinho um gargalo de processamento da aplicação.

A tela ao vivo mostrou blocos coloridos nas texturas de Sponza. Os arquivos
`sponza_fabric_diff.ktx` e `sponza_column_c_diff.ktx` usam o formato GL
`0x93d7`: ASTC 8×8 sRGB, com 11 níveis de mip. Essa corrupção não é avaliada
integralmente pelas pequenas amostras de luminância do benchmark. O selo
`valid` não certifica todos os pixels nem todas as texturas.

Os testes 4K de subpasses e barreiras só são programados quando a versão
base fica abaixo de 8 ms. Sua ausência nesse JSON não é uma falha de formato.
O JSON contém propriedades de 204 formatos e nenhuma tabela de resultados
de execução por formato. [Inventário completo](public/analysis.json).

## DirectX e Switch

| Alvo | Problema efetivamente encontrado | Tratamento |
|---|---|---|
| Switch/Fauxium/Eden | `occlusionQueryPrecise`, cópia no mesmo command buffer | Corrigido e verificado no Faux; não certifica todos os jogos |
| DX9 e DX10 | Mesma falha de oclusão | Corrigido; classificação posterior do aplicativo ainda deve ser recolhida |
| DX10.1, DX11 e DX11.1 | Classificação herdada do requisito de DX10 | A falha comum foi removida; não havia cinco falhas independentes |
| DX12 níveis 11_0 a 12_1 | Classificação herdada e requisitos não medidos | Corrigida a falha comum; preparada auditoria de limites, descritores, sparse, minmax e interlock |
| DX12 Ultimate/12_2 | `VK_EXT_mesh_shader` ausente | **Continua sem implementação validada nesta candidata**; não acrescentar só a string |

As avaliações de DX9–11 do aplicativo usam DXVK 1.10.3. As necessidades da
versão instalada no Winlator e dos jogos precisam de confirmação própria.
O README primário do [vkd3d-proton 3.0.1](https://raw.githubusercontent.com/HansKristian-Work/vkd3d-proton/v3.0.1/README.md)
explica os requisitos de Vulkan 1.3, descriptor indexing e extensões adicionais.
A sonda `vk-compatibility-audit-probe` registra esses limites sem declarar
suporte a um feature level apenas porque uma extensão apareceu.

A informação anterior do aparelho registra MEC firmware 4 e
`has_taskmesh_indirect0_bug=1`. O backend desabilita task/mesh por essa
proteção. A numeração do firmware Samsung não prova equivalência com a
numeração AMD. Remover a proteção por conveniência não constitui uma
implementação. Mesh/task exigem validar geração de shader, draw indireto,
contagem zero, filas e sincronização. O stock também não forneceu mesh shader.

## Extensão exclusiva do stock

`VK_KHR_shared_presentable_image` depende do loader Android e do contrato
privado do driver. Foi preparado o suporte condicional a `sharedImage`,
consulta real de alocação com `AHARDWAREBUFFER_USAGE_FRONT_BUFFER`, seleção
de uso Gralloc e proteção das imagens compartilhadas contra compressão
incompatível. A indisponibilidade do allocator mantém o recurso ausente.
O release sem semáforos passa a respeitar o trabalho anterior da queue.

A sonda preparada verifica um buffer Gralloc real, importação, repetição de
release, fences e leitura de pixels. Ela **não substitui** o teste com o
compositor lendo a imagem ao mesmo tempo. A extensão só pode ser promovida
após essa validação. No Android, o loader anuncia a extensão a partir da
propriedade; ela não deve ser inserida artificialmente na lista do ICD.
[Contrato Android](https://source.android.com/docs/core/graphics/implement-vulkan),
[especificação Vulkan](https://docs.vulkan.org/refpages/latest/refpages/source/VK_KHR_shared_presentable_image.html).

## Ampliações preparadas, ainda sem validação no aparelho

- RGB/BGR8 UNORM, SNORM, UINT, SINT e sRGB: backing de quatro canais,
  preservando o tipo, a transferência de cor e todos os component swizzles.
- RGB16 UNORM, SNORM, UINT, SINT e SFLOAT: mesmo princípio, com pitch de
  seis bytes da aplicação e oito bytes do backing. Filtros problemáticos
  de 16 bits continuam sem anúncio.
- Restrições preservadas para esses fallbacks: 2D optimal, uma amostra,
  sampled/transfer/host transfer, flags=0. Não anunciar storage, attachment,
  blit, cube, sparse, imagens mutáveis ou importação AHB desses formatos.
- ASTC8×8 nativo: os códigos 140/168 são **candidatos a validar**, não uma
  descoberta confirmada. Preparada comparação byte a byte com texturas
  reais do stock em todos os níveis de mip, UNORM e sRGB.
- BC5/BC7: retorno ao decoder sem recompressão com perda por padrão.
  Recompressão ASTC fica opt-in. Isso pode aumentar memória do backing;
  precisa de teste de qualidade e desempenho. BC1–BC3 e BC6H são preservados.

Os formatos RGB32 que já tinham acesso linear ficam no caminho existente.
USCALED/SSCALED são sobretudo formatos de vértice e não ganham amostragem
de imagem por simples alteração de flags. D24/X8D24 não estão disponíveis
nessa base RADV; aplicativos de DirectX precisam do fallback já usado pelos
tradutores. PVRTC permanece no conversor separado: **não foi integrado
automaticamente ao driver**.

## Os 17 recursos `unsupported`

Não existe indicação no relatório de que esses 17 bits falharam ao executar:
o driver não os oferece. Não promover sem backend e testes.

| Grupo | Bits | Motivo para manter desativado |
|---|---|---|
| Sparse MSAA | sparseResidency2Samples, 4Samples, 8Samples, 16Samples | Residência sparse multiamostra não implementada/validada; MSAA comum é outra capacidade |
| Stream dinâmico | extendedDynamicState3RasterizationStream | Seleção dinâmica de stream não implementada; transform feedback básico já passou |
| Conservative raster | extendedDynamicState3ExtraPrimitiveOverestimationSize | Tamanho adicional dinâmico não disponível; não equivale ao recurso básico |
| Blend avançado | extendedDynamicState3ColorBlendAdvanced | Backend dessa operação não implementado |
| Viewport | extendedDynamicState3ViewportWScalingEnable, ViewportSwizzle | Swizzle estático existente não implementa atualização dinâmica |
| Cobertura | extendedDynamicState3CoverageToColorEnable, CoverageToColorLocation, CoverageModulationMode, CoverageModulationTableEnable, CoverageModulationTable, CoverageReductionMode | Operações opcionais sem caminho dinâmico validado nessa arquitetura |
| Fragment tests | extendedDynamicState3RepresentativeFragmentTestEnable | Recurso opcional sem implementação |
| Shading rate | extendedDynamicState3ShadingRateImageEnable | Caminho de imagem NV diferente do fragment shading rate KHR |

`shaderFloat64`, `shaderResourceMinLod`, `shaderResourceResidency`, opções de
depth bias e outros 64 `untested` estão anunciados, mas esse aplicativo não
possui uma verificação para eles. Uma mudança no driver não cria os testes
que faltam no aplicativo. A lista exata está no inventário JSON.

## Estado da preparação

O código da candidata ampliada compila para Android arm64/API 34 e passa no
replay dos patches. Os testes host usam as funções C exatas: 13 casos de
exportação segura, oito de release e oito de disponibilidade do front buffer.
As sondas novas compilam; compilação não confirma renderização.

Validar a candidata ampliada antes de instalar no contêiner ou publicar
como release. Se uma ampliação falhar, manter o binário parcial já testado
como controle e corrigir a ampliação, sem forjar resultados.

Após reconectar ADB, restaurar a propriedade temporária
`debug.radv_xclipse_perf` ao valor vazio e `accelerometer_rotation=1`.
A tentativa de restauração ocorreu depois da desconexão e falhou.
