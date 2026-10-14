# Expansão de extensões — lote de 20 candidatos

A entrega atual é [Paridade, 14/10](../radv-integration/magellan-quasar4-parity/README.md). A triagem abaixo é histórica. Nome anunciado, feature opcional e execução são verificados separadamente; não copiar flags sem implementação.

Pedido de 2026-10-06: buscar aproximadamente **20 acréscimos reais**, sem
regredir o Cuphead. Na rodada extensions3, três. **Atualização:** o pedido
seguinte (250, sem ADB) levou 0043/0044 ao extensions250; os itens 4–7, 9 e 10
abaixo foram implementados lá, **sem teste no aparelho**
([resultados](../../data/devices/SM-S926B/2026-10-06-vulkan-extensions-250/RESULTS.md)).
Os gates 11–18 continuam fechados.
Controle ativo: perf-restored; candidato separado: extensions3.
[Provas e pendências](../../data/devices/SM-S926B/2026-10-06-vulkan-extensions-37/RESULTS.md).

## Triagem do driver

| # | Extensão candidata | Resultado da revisão / requisito que falta |
| --- | --- | --- |
| 1 | EXT_debug_marker | Implementada / PROVEN CPU/API no S926B, diretamente e via Wrapper, em extensions2; reexecução na build final extensions3 pendente |
| 2 | EXT_pipeline_properties | Implementação real / PROVEN CPU/API no S926B, quatro tipos de pipeline; reexecução final pendente |
| 3 | NV_fragment_shader_barycentric | Implementada; quatro modos de renderização NV/KHR passam no 940. Comparação de bytes e execução NV através do Wrapper pendentes após queda do ADB |
| 4 | NV_descriptor_pool_overallocation | OPEN. Pools RADV têm limites fixos de objetos/espaço; requer crescimento real, free/reset/destruição, OOM e prova de descriptors na GPU. Não basta aceitar as flags |
| 5 | VALVE_descriptor_set_host_mapping | OPEN. Mapeamento existe internamente, mas faltam APIs, contrato de offsets/stride e cópia correta por tipo, inclusive dados dinâmicos fora do blob. Extensão intencionalmente específica/sem especificação pública completa; não alegar ganho no VKD3D atual |
| 6 | VALVE_buffer_device_address_allocation_alignment | OPEN. Precisa honrar alinhamento solicitado em alocação nativa, sparse e caminhos pertinentes de import/export/replay. Não prometer alinhamento alto apenas mudando a propriedade |
| 7 | EXT_vertex_attribute_robustness | OPEN. Exige auditar prologs/fetch e a semântica específica de atributos; robustness2 já anunciado não prova esta extensão |
| 8 | EXT_legacy_dithering | OPEN. Sem implementação RADV identificada; precisa estado e resultado de dithering em todos os caminhos pertinentes |
| 9 | NV_shader_subgroup_partitioned | OPEN. Registry/enum não são lowering: faltam handlers de partição e operações partitioned no VTN desta base |
| 10 | EXT_shader_subgroup_partitioned | OPEN. Mesma classe do NV, com feature próprio; implementar/provar redução e scans com máscaras e lanes inativas antes de expor |
| 11 | EXT_mesh_shader | Gate mantido. Requer NGG/ACO/compute e ausência do bug de firmware indirect-count zero; não zerar `has_taskmesh_indirect0_bug` por analogia com geometria GFX11 |
| 12 | KHR_cooperative_matrix | Gate GFX11 mantido. Precisa prova específica de WMMA, layout, tipos e resultados no shader core 940 |
| 13 | EXT_cooperative_matrix_maintenance1 | Gate cooperativo mantido; não é uma implementação independente que dispense WMMA |
| 14 | NV_cooperative_matrix2 | Gate cooperativo + opção drirc mantidos; sem provas das operações/tipos adicionais |
| 15 | KHR_shader_bfloat16 | Gate mantido. A própria base registra restrição de precisão em GFX11–11.5; requer semântica/rounding e ISA reais |
| 16 | EXT_shader_float8 | Gate >=GFX11_7 mantido. Não expor tipos/instruções por semelhança de nome do core |
| 17 | EXT_shader_split_barrier | Gate >=GFX12 mantido. Requer semântica de chegada/espera, memória compartilhada e operações reais |
| 18 | KHR_unified_image_layouts | Gate mantido. Também exige garantia de desempenho de GENERAL, não apenas uma imagem com pixels corretos |
| 19 | EXT_texture_compression_astc_hdr | NOT TESTED. Suporte ASTC LDR ou um encoder BCn→ASTC não provam HDR. Nenhum caminho BCn/ASTC recente foi reintroduzido |
| 20 | EXT_shader_long_vector | OPEN. Exige frontend, tipos/layout e lowering das operações de vetores longos; reconhecer enums no header não basta |

Os três primeiros não habilitam automaticamente os demais. Vídeo/VCN,
protected/TMZ, extensões de outros sistemas operacionais e WSI são outra
classe de trabalho, não maneiras de completar a contagem.

Referências primárias: [NV/EXT partitioned](https://docs.vulkan.org/refpages/latest/refpages/source/VK_EXT_shader_subgroup_partitioned.html),
[pools expansíveis](https://docs.vulkan.org/refpages/latest/refpages/source/VK_NV_descriptor_pool_overallocation.html),
[host mapping VALVE e sua restrição de escopo](https://docs.vulkan.org/refpages/latest/refpages/source/VK_VALVE_descriptor_set_host_mapping.html),
[alinhamento de BDA](https://docs.vulkan.org/refpages/latest/refpages/source/VK_VALVE_buffer_device_address_allocation_alignment.html),
[garantia de unified layouts](https://docs.vulkan.org/refpages/latest/refpages/source/VK_KHR_unified_image_layouts.html).
Gates e mecanismos conferidos na fonte Mesa pinada: `radv_physical_device.c`,
`ac_gpu_info.c`, `radv_descriptor_set.c`, `radv_descriptor_pool.c`,
`radv_device_memory.c`, `radv_buffer.c` e `vtn_subgroup.c`.

## Outra frente: 20 anúncios existentes que não chegam pelo Wrapper

O [inventário mecânico](../../data/devices/SM-S926B/2026-10-06-vulkan-extensions-37/registry-inventory-baseline.json)
confronta o registry pinado com as duas listas realmente coletadas. Há
**23** nomes no ICD e não na rota Wrapper, e sete nomes WSI no sentido inverso.
Não confundir esta diferença com 23 implementações novas no driver.

Vinte desses nomes são candidatos de interoperabilidade: KHR_maintenance8–11,
KHR_robustness2, KHR_depth_clamp_zero_one,
EXT_shader_uniform_buffer_unsized_array, EXT_zero_initialize_device_memory,
KHR_copy_memory_indirect, KHR_device_address_commands, KHR_device_fault,
KHR_extended_flags, KHR_internally_synchronized_queues,
KHR_shader_constant_data, KHR_shader_fma, KHR_shader_untyped_pointers,
EXT_custom_resolve, EXT_primitive_restart_index, EXT_hdr_metadata e
VALVE_shader_mixed_float_dot_product.

Não contar `ANDROID_native_buffer`: é interface privada loader/driver,
não extensão pública de aplicações. Descriptor heap e shader abort ficam
fora deste lote conservador de interoperabilidade. Isso não altera o fato
de que o ICD já os anuncia.

Atualizar apenas nomes/XML não é suficiente: conferir features, cadeia
pNext, entrypoints, unwrap dos handles e objetos WSI; compilar e provar a
rota completa. HDR metadata, por exemplo, recebe um swapchain que pertence
ao Wrapper, não ao ICD Android. Não encaminhar esse handle bruto.
Não foi trocado/recompilado o Wrapper instalado nesta rodada; seu revision
exato continua desconhecido. Nenhum transcode foi restaurado.

O registry contém 435 nomes device Vulkan neste inventário, incluindo a
interface privada Android. Muitos são específicos de plataforma/hardware;
**435 não é um alvo de suporte para o 940**. O inventário marca explicitamente
`execution_proven=false` mesmo quando a enumeração anuncia uma extensão.
