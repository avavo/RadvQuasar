# Extensões Vulkan — suporte, utilidade e gates

Atualização de 14/10/2026: a entrega [Paridade](../radv-integration/magellan-quasar4-parity/README.md) acrescenta a união de 13 extensões ausentes nos relatórios RADV/stock. A tabela do perfil identifica implementação e limites por extensão; GPA fornece timestamps, matrizes usam ALU de subgrupo e apresentação usa o loader Android. As contagens abaixo pertencem às versões datadas de 06/10.

Atualizado em 2026-10-06. Baseline ativo: **perf-restored**. Candidatos
separados: **extensions3** (0040–0042) e **extensions250** (0040–0044), sem
reintroduzir BCn/ASTC retirados.
[Resultados extensions3](../../data/devices/SM-S926B/2026-10-06-vulkan-extensions-37/RESULTS.md) ·
[resultados extensions250](../../data/devices/SM-S926B/2026-10-06-vulkan-extensions-250/RESULTS.md).

## Contagens observadas, não metas artificiais

| Rota da sonda | Perf-restored | Extensions3 | Extensions250 | Instance | API |
| --- | --- | --- | --- | --- | --- |
| ICD direto | 223 device | 226 device | **250 device** | 8, inalterado | 1.4.363 |
| Loader + Wrapper instalado | 207 device | INCOMPLETE; extensions2 mediu 209 | 227 device (7 das 24 novas filtradas) | 24 | 1.4.363 |
| Interface do emulador, relato do usuário | 226 | NOT TESTED | NOT TESTED | Critério desconhecido | Não medido na UI |

Device/instance não são contagens intercambiáveis. Não há garantia de um
total independente de launchers que filtram/extensões ou implementam WSI.
O snapshot Ludashi antigo 223/209 pertence àquela execução, não à rota atual.

## Acréscimos implementados e testados

| Extensão | Utilidade | Prova / limite |
| --- | --- | --- |
| VK_EXT_debug_marker / 0040 | Nomes/tags de objetos e regiões/pontos em command buffers para ferramentas de debug | Cinco APIs, primary/secondary/reset, direto/Wrapper PASS no S926B; CPU, sem RGP/SQTT ou submit |
| VK_EXT_pipeline_properties / 0041 | Identificador de objeto pipeline para correlacionar metadata/registros de ferramentas | Implementação real, 32 pipelines de quatro tipos, 4.096 leituras concorrentes, guards; direto/Wrapper e controle sem cache PASS; CPU, sem executar shaders |
| VK_NV_fragment_shader_barycentric / 0042 | Compatibilidade com aplicações que usam o nome NV para funcionalidade KHR já existente | GPU: perspectiva/no-perspective/interpolação manual/indexação dinâmica, 1024 pixels por rota, wrong=0/guards=0 no stock KHR, perf-restored KHR e extensions3 KHR/NV; Wrapper NV/readback byte-exato pendentes |

Nenhum dos três implica FPS maior nem torna todos os jogos compatíveis.
0040/0041 foram provados no extensions2; reexecução na build final pendente.
IDs de 0041 são estáveis durante a vida do objeto, não cache keys entre runs.
[Debug marker](https://docs.vulkan.org/refpages/latest/refpages/source/VK_EXT_debug_marker.html) ·
[Pipeline properties](https://docs.vulkan.org/refpages/latest/refpages/source/VK_EXT_pipeline_properties.html).

## Lote extensions250 (0043/0044) — sondas GPU PASS, jogos pendentes

24 nomes novos, todos só no 940. Utilidade prática para os tradutores:
DXVK usa NV_descriptor_pool_overallocation (sem descriptor buffer);
vkd3d-proton usa VALVE_descriptor_set_host_mapping,
VALVE_buffer_device_address_allocation_alignment e
NV_shader_subgroup_partitioned (WaveMatch/WaveMultiPrefix). O resto são
aliases (KHR_pipeline_library_group_handles, EXT_vertex_attribute_robustness,
QCOM_render_pass_store_ops, NV_copy_memory_indirect, NV_dedicated_allocation),
dicas que a spec permite ignorar (EXT_frame_boundary, SEC_throttle_hint,
SEC_amigo_profiling, AMD_pipeline_compiler_control, AMD_rasterization_order
com ordem estrita), informação (MSFT_layered_driver, AMD_shader_info,
EXT_subpass_merge_feedback, bits IMG/NV de formato) e comportamentos novos
(EXT_image_tiling_control, SEC_pipeline_cache_incremental_mode,
AMD_shader_fragment_mask com máscara identidade). Mecanismo por extensão no
[README do 0044](../radv-integration/mesa-26.3-devel/extensions-batch250-20261006/README.md).

Fora de propósito: NV_raw_access_chains (DXVK 2.7.1 a usa em todo SSBO D3D11;
sem ganho no AMD), QCOM_multiview_per_view_render_areas (ignorar violaria
load/store). Esconder sem rebuild: `RADV_XCLIPSE_DISABLE_EXTENSIONS` ou
`setprop debug.radv_xclipse_noext`, por nome ou `batch250`.

## Onde há utilidade prática para expandir depois

| Grupo | Estado atual / próximo critério |
| --- | --- |
| Maintenance5–11, pipeline binary, robustness2, host image copy, descriptor buffer/heap, shader object, DGC | Já anunciados no ICD; não contar como novos. Validação específica de API/execução continua necessária |
| Maintenance8–11, descriptor heap, KHR robustness2, novos comandos de endereço/fault | Ausentes na rota Wrapper medida, apesar de anunciados no ICD. Atualizar/interoperar o Wrapper é trabalho distinto; não restaurar BCn/ASTC para aumentar a lista |
| VK_NV_fragment_shader_barycentric | Implementado e PROVEN GPU nos controles diretos; conferir readbacks entre drivers e Wrapper quando o ADB voltar |
| Mesh/task | Mesa exige NGG, ACO, compute queue e ausência de bug de firmware em indirect count zero. Não contornar gate com base apenas no shader core GFX11; investigar e provar dispatch/draw/indirect antes |
| Cooperative matrix/BFloat16/Float8/split barrier | Gates distintos de gfx/IP/ISA. Mistura GFX10_3/GFX11 do 940 não basta para provar instruções/semântica. Permanecem fechados |
| Unified image layouts | Exige garantia de desempenho de GENERAL, não só pixels corretos. Não habilitado por analogia com GFX11 |
| Protected pipeline/TMZ, vídeo, present_id2/wait2 | Dependem de kernel/queues/WSI real. Não anunciar ausências como implementadas |

O alias NV/KHR inclui a mesma funcionalidade segundo o
[Khronos](https://docs.vulkan.org/refpages/latest/refpages/source/VK_NV_fragment_shader_barycentric.html),
mas isso não substitui a prova no caminho 940. Unified layouts inclui uma
[garantia de performance](https://docs.vulkan.org/refpages/latest/refpages/source/VK_KHR_unified_image_layouts.html).

Mapa completo: [23 anúncios ICD ausentes no Wrapper e sete exclusivos WSI](../../data/devices/SM-S926B/2026-10-06-vulkan-extensions-37/wrapper-filter-map.json).
Na fonte local do leegao, `wrapper_setup_device_extensions` só passa nomes
presentes no registry compilado e que não estejam no filtro. **SUPPORTED por
fonte** para esse mecanismo, não prova de qual revisão gerou o binário instalado.
Não houve rebuild/troca do Wrapper.

## Regras para os próximos lotes

Preservar perf-restored como controle; acrescentar recursos isolados, com
entrypoints/features/dependências e probes de semântica. Testar direto e
Wrapper; separar count de execução e de compatibilidade de jogo. Regressão
GPU só com jogo fechado. Usuário encerrou o Cuphead; executadas 57 cenas em
cada build, 52 DONE/cinco SKIP iguais e counters estáveis. Comparação dos
arquivos ficou pendente pela desconexão ADB; não declarar pixels exatos.
Perfil novo só vira ativo após
validação pertinente; contagens não são substitutos de suporte real/CTS.

[Lote de 20 candidatos, limites de implementação e 20 nomes existentes
filtrados pelo Wrapper](vulkan-extension-expansion.md). Os gates de
firmware/ISA (mesh, cooperative matrix, bfloat16/float8, split barrier,
unified layouts) continuam fechados também no extensions250.
