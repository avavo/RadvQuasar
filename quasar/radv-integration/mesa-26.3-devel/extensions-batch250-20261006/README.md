# 0044 — lote até 250 extensões, somente Xclipse 940

Base: perf-restored + 0040–0043; BCn/ASTC 0030–0032 continuam excluídos.
Com 0043 (3) e 0044 (21), o ICD direto passa de **226 para 250** extensões
device, medidas no S926B; pelo Wrapper do Winlator, 227 (7 nomes novos são
filtrados pelo registry dele). `vk-batch250-probe` PASS na GPU, direto e
pelo Wrapper. Patch gerado mecanicamente por `verify-mesa-series.py --emit-delta`.

| Extensão | O que o driver faz |
| --- | --- |
| KHR_pipeline_library_group_handles | Nome KHR do EXT já anunciado; mesmo sType/feature `pipelineLibraryGroupHandles` |
| EXT_frame_boundary | Aceita `VkFrameBoundaryEXT` (marcação para ferramentas); spec permite ignorar |
| EXT_image_tiling_control | MIN_SIZE pede blocos 4 KiB sob a mesma regra do MESA_image_alignment_control (sem DCC/FMASK, não attachment); MAX_PERFORMANCE = seleção padrão |
| EXT_subpass_merge_feedback | Relata status/descrição reais: subpasses nunca são fundidos (cada um vira dynamic rendering) |
| EXT_vertex_attribute_robustness | Nome antigo do comportamento que KHR_maintenance9, já anunciado, garante |
| EXT/NV_shader_subgroup_partitioned | `OpGroupNonUniformPartition` e reduce/scan particionados em loop waterfall (uma iteração por partição, scans nativos); bit `PARTITIONED` anunciado |
| AMD_rasterization_order | Aceita RELAXED, mas o 940 mantém ordem estrita (permitido); OUT_OF_ORDER nunca é ligado fora de GFX8–9 |
| AMD_pipeline_compiler_control | Struct sem flags definidas; nada a fazer |
| AMD_shader_info | `vkGetShaderInfoAMD`: estatísticas, binário; disassembly se capturado |
| AMD_shader_fragment_mask | Sem FMASK: máscara identidade `0x76543210` e fetch por amostra (`txf_ms`), sem ler descritor FMASK inexistente |
| IMG_filter_linear_2d | Bit de formato só onde filtro linear já existe |
| MSFT_layered_driver | `underlyingAPI = NONE`: driver nativo |
| QCOM_render_pass_store_ops | `STORE_OP_NONE_QCOM` é o `STORE_OP_NONE` core |
| SEC_amigo_profiling | Timestamps do app aceitos e ignorados (dica) |
| SEC_pipeline_cache_incremental_mode | `vkGetPipelineCacheData` devolve só objetos ainda não devolvidos; consulta de tamanho não marca nada |
| SEC_throttle_hint | Dica aceita e ignorada; spec não exige comportamento |
| NV_copy_memory_indirect | Entrypoints NV sobre o KHR_copy_memory_indirect existente |
| NV_dedicated_allocation | Struct NV tratada como alocação dedicada KHR |
| NV_dedicated_allocation_image_aliasing | Feature; RADV não restringe qual imagem é ligada à memória dedicada |
| NV_linear_color_attachment | Bit nos formatos lineares que já são color attachment |

**Retirada do lote anterior não salvo:** NV_raw_access_chains. DXVK 2.7.1
usa raw access chains em todo acesso SSBO de jogos D3D11 quando o recurso
existe, e o lowering era escalar com `if` por componente: risco direto ao
Cuphead sem ganho no AMD (o hardware já checa limites). Também ficou de fora
QCOM_multiview_per_view_render_areas: ignorar as áreas por view faria
load/store fora delas.

Correções sobre o rascunho não salvo: enum inexistente do merge feedback,
`nir_imm_vec`/`nir_build_addr_iadd` inválidos, capability EXT ausente,
bit PARTITIONED ausente (vkd3d-proton exige), OOO rast ligado no 940, 4 KiB
sem a regra de DCC/FMASK, modo incremental só anunciado.

**Desligar sem rebuild:** `RADV_XCLIPSE_DISABLE_EXTENSIONS` ou
`setprop debug.radv_xclipse_noext`, lista separada por vírgula/espaço, com
ou sem `VK_`; o token `batch250` esconde as 24 novas (0043+0044).

Uso por tradutores (fonte local): DXVK usa NV_descriptor_pool_overallocation
(0043) quando não usa descriptor buffer; vkd3d-proton usa VALVE_* (0043) e
NV_shader_subgroup_partitioned. As demais não são consultadas por DXVK 2.7.1
nem vkd3d-proton. [Resultados](../../../../data/devices/SM-S926B/2026-10-06-vulkan-extensions-250/RESULTS.md).
