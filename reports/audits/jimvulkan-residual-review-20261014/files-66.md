# Segunda revisão dos 66 arquivos

| Arquivo | Linhas coincidentes | Decisão atual |
|---|---:|---|
| `include/android_stub/sync/sync.h` | 7 | Stub Android idÃªntico ao upstream Mesa apÃ³s normalizar LF; declaraÃ§Ã£o sync_wait e macros ABI preservadas. |
| `src/amd/addrlib/src/amdgpu_asic_addr.h` | 1 | FAMILY_MGFX=0x93 Ã© identificador exposto pelo kernel; constante preservada. |
| `src/amd/common/ac_cmdbuf.c` | 4 | OpÃ§Ãµes e traduÃ§Ã£o/polÃ­tica de registradores prÃ³prias; dumps herdados removidos. EmissÃ£o PM4 usa interfaces Mesa. |
| `src/amd/common/ac_cmdbuf.h` | 3 | Macros encaminham Ã  traduÃ§Ã£o prÃ³pria derivada do kernel Samsung; bits PM4 e assinatura de validaÃ§Ã£o VA32 sÃ£o interface preservada. |
| `src/amd/common/ac_descriptors.c` | 1 | A condiÃ§Ã£o restante seleciona o layout real dos descritores. A montagem especial MSAA foi substituÃ­da e testada. |
| `src/amd/common/ac_gpu_info.c` | 26 | Restam descriÃ§Ã£o de memÃ³ria, IDs/aliases de famÃ­lia, seleÃ§Ã£o de campos e chamadas de adaptaÃ§Ã£o. Overrides de encoding/CLEAR_STATE foram substituÃ­dos por polÃ­tica prÃ³pria. |
| `src/amd/common/ac_gpu_info.h` | 2 | Enum de modelo e desc_gfx_level sÃ£o contratos entre mÃ³dulos; polÃ­tica ISA substituÃ­da pelo contrato prÃ³prio. |
| `src/amd/common/ac_linux_drm.c` | 6 | ExportaÃ§Ã£o usa quasar_sync_prepare_export; fallback limitado a EINVAL/EOPNOTSUPP, sem mudar o deadline. |
| `src/amd/common/ac_mgfx2_kmap.h` | 0 | Tabela herdada removida; 352 registros derivados do kernel Samsung em 162 intervalos e busca binÃ¡ria prÃ³pria. |
| `src/amd/common/ac_shader_util.c` | 0 | Bloco GLC/DLC herdado foi substituÃ­do por consulta Ã  polÃ­tica prÃ³pria; nenhum match contextual residual neste arquivo. |
| `src/amd/common/ac_surface.c` | 1 | AtribuiÃ§Ã£o cmask_size=0 permanece, agora sob decisÃ£o da polÃ­tica prÃ³pria; nÃ£o Ã© um mÃ³dulo herdado completo. |
| `src/amd/common/amd_family.c` | 1 | gfx1100 Ã© o nome do alvo ISA; dado preservado. |
| `src/amd/compiler/aco_insert_NOPs.cpp` | 0 | Bloco NSA herdado foi substituÃ­do por tabela de decisÃ£o prÃ³pria; nenhum match contextual residual neste arquivo. |
| `src/amd/compiler/aco_insert_waitcnt.cpp` | 1 | DecisÃµes de mensagens/temporizaÃ§Ã£o usam quasar_isa_policy; retorno e integraÃ§Ã£o ACO sÃ£o infraestrutura Mesa. |
| `src/amd/compiler/aco_interface.cpp` | 0 | PermissÃµes ACO usam contrato ISA prÃ³prio no lugar dos booleanos herdados. |
| `src/amd/compiler/aco_ir.cpp` | 0 | RepresentaÃ§Ã£o e consultas de permissÃµes do programa usam contrato ISA prÃ³prio. |
| `src/amd/compiler/aco_ir.h` | 0 | RepresentaÃ§Ã£o anterior de permissÃµes substituÃ­da pelo contrato prÃ³prio; IR Mesa preservada. |
| `src/amd/compiler/instruction_selection/aco_select_nir.cpp` | 1 | Ãšnica coincidÃªncia Ã© include ac_shader_util.h; interface de seleÃ§Ã£o NIR/ACO mantida. |
| `src/amd/vulkan/meson.build` | 0 | Alvos herdados NIR/BC removidos; compila mÃ³dulos prÃ³prios e sete variantes do shader BC. |
| `src/amd/vulkan/meta/radv_meta.c` | 0 | FinalizaÃ§Ã£o do decoder antigo removida; pipelines prÃ³prios usam o ciclo de vida de objetos meta Mesa. |
| `src/amd/vulkan/meta/radv_meta.h` | 0 | Histograma e API BC herdados removidos; APIs prÃ³prias para decode e conclusÃ£o de upload. |
| `src/amd/vulkan/meta/radv_meta_bc_decode.c` | 0 | Arquivo removido; quasar_meta_bc.c usa duas bindings, sete destinos tipados e nenhum histograma global. |
| `src/amd/vulkan/meta/radv_meta_copy.c` | 11 | Rotas de upload/cÃ³pia chamam decoder e conclusÃ£o prÃ³prios; estruturas VkImageSubresource e seleÃ§Ã£o ASTC/BC sÃ£o integraÃ§Ã£o preservada. |
| `src/amd/vulkan/nir/radv_nir.h` | 0 | ProtÃ³tipos dos trÃªs passes herdados removidos; consumidores usam mÃ³dulo raster prÃ³prio. |
| `src/amd/vulkan/nir/radv_nir_lower_descriptors.c` | 2 | Campo/cÃ³pia de desc_gfx_level transportam o layout de hardware para NIR; interface preservada. |
| `src/amd/vulkan/nir/radv_nir_lower_passthrough_gs.c` | 0 | Arquivo removido; novo pass em quasar_nir_raster.c clona metadados e calcula limites por primitiva. |
| `src/amd/vulkan/nir/radv_nir_lower_viewport_mask.c` | 0 | Arquivo removido; resoluÃ§Ã£o prÃ³pria da mÃ¡scara, incluindo Ã­ndice dinÃ¢mico. LimitaÃ§Ã£o conhecida de broadcast mÃºltiplo permanece. |
| `src/amd/vulkan/nir/radv_nir_lower_viewport_swizzle.c` | 0 | Arquivo removido; novo pass com saÃ­das temporÃ¡rias e commit no fim do estÃ¡gio/emissÃ£o, preservando atualizaÃ§Ãµes parciais. |
| `src/amd/vulkan/radv_android.c` | 13 | InferÃªncia validada de stride prÃ³pria; adaptador linear refeito e limitado a formatos de bloco 1x1. Estruturas e release comum do Vulkan mantidos. |
| `src/amd/vulkan/radv_buffer_view.c` | 1 | Chamada Mesa usa desc_gfx_level para respeitar o layout real dos descritores; interface preservada. |
| `src/amd/vulkan/radv_cmd_buffer.c` | 24 | Ainda existem condiÃ§Ãµes/emissÃµes PM4 do porte: override de contexto, reuso NGG, estado blend e flush de culling. SÃ£o cÃ³digo executÃ¡vel de compatibilidade, nÃ£o meras declaraÃ§Ãµes ABI. |
| `src/amd/vulkan/radv_descriptors.h` | 1 | ConstruÃ§Ã£o de descritores usa interface Mesa e layout real do hardware; chamada preservada. |
| `src/amd/vulkan/radv_device.c` | 2 | gfx11_isa transporta a geraÃ§Ã£o ISA para compilaÃ§Ã£o; adaptaÃ§Ã£o de configuraÃ§Ã£o preservada. |
| `src/amd/vulkan/radv_device.h` | 0 | IntegraÃ§Ã£o atualizada para diagnÃ³stico/configuraÃ§Ã£o prÃ³prios; detector nÃ£o retÃ©m delta textual. |
| `src/amd/vulkan/radv_device_memory.c` | 0 | Dump de alocaÃ§Ã£o herdado removido; alocador Mesa e flags do kernel preservados. |
| `src/amd/vulkan/radv_formats.c` | 3 | LimitaÃ§Ã£o de capabilities e seleÃ§Ã£o de carrier/native formatos foram substituÃ­das por polÃ­tica prÃ³pria. Restam assinatura da API e chamada de integraÃ§Ã£o do decoder prÃ³prio. |
| `src/amd/vulkan/radv_formats.h` | 2 | ProtÃ³tipos ASTC/ETC2 sÃ£o interface entre mÃ³dulos; mantidos. |
| `src/amd/vulkan/radv_image.c` | 4 | Permanecem restriÃ§Ã£o FMASK, seleÃ§Ã£o de carrier e guarda de metadados em BO linear; cÃ³digo de compatibilidade explÃ­cito, nÃ£o atribuÃ­do como invenÃ§Ã£o nossa. |
| `src/amd/vulkan/radv_image_view.c` | 2 | As duas cÃ³pias da montagem especial FMASK foram removidas; chamadas Mesa de reconstruÃ§Ã£o do descritor permanecem. |
| `src/amd/vulkan/radv_instance.c` | 2 | AnÃºncio estÃ¡tico herdado de primeira entrada removido; restam includes triviais coincidentes. |
| `src/amd/vulkan/radv_physical_device.c` | 20 | Permanecem anÃºncios de capacidades, classificaÃ§Ã£o GPU, bus e integraÃ§Ã£o do orÃ§amento do alias. FinalizaÃ§Ã£o dos tipos UMA foi substituÃ­da por operaÃ§Ã£o prÃ³pria validada. |
| `src/amd/vulkan/radv_physical_device.h` | 2 | Estado de formato nativo e Ã­ndice de heap sÃ£o interfaces usadas pelas novas implementaÃ§Ãµes. |
| `src/amd/vulkan/radv_pipeline_graphics.c` | 0 | OrquestraÃ§Ã£o prÃ³pria dos passes raster, limpeza SSA apÃ³s swizzle e mediÃ§Ã£o de pipeline com guarda de relÃ³gio; blocos anteriores removidos. |
| `src/amd/vulkan/radv_queue.c` | 11 | EmissÃµes de preamble e reset CP_PERFMON continuam preservadas. SÃ£o adaptaÃ§Ã£o executÃ¡vel ao hardware; leitura de opÃ§Ãµes jÃ¡ Ã© prÃ³pria. |
| `src/amd/vulkan/radv_radeon_winsys.h` | 2 | Bit cacheable e marca imported sÃ£o contratos de propriedade usados pelo pool novo; declaraÃ§Ãµes preservadas. |
| `src/amd/vulkan/radv_shader.c` | 4 | Pass passthrough, permissÃµes ISA e parsing de overrides prÃ³prios; alvo GFX11 e restriÃ§Ã£o NGG mantidos por requisito do hardware. |
| `src/amd/vulkan/radv_shader.h` | 0 | Chave de viewport usa empacotamento prÃ³prio: 16 seletores de 16 bits, no lugar da representaÃ§Ã£o anterior. |
| `src/amd/vulkan/tools/radv_debug_hang.c` | 0 | Override de diretÃ³rio refeito com detecÃ§Ã£o de truncamento e rejeiÃ§Ã£o de caminho vazio; fallback upstream mantido. |
| `src/amd/vulkan/winsys/amdgpu/radv_amdgpu_bo.c` | 23 | Restam integraÃ§Ã£o VA32, normalizaÃ§Ã£o VRAM/GTT, marcaÃ§Ã£o de importados e adaptaÃ§Ã£o da reutilizaÃ§Ã£o ao pool prÃ³prio. Esses trechos executÃ¡veis continuam listados. |
| `src/amd/vulkan/winsys/amdgpu/radv_amdgpu_bo.h` | 0 | IntegraÃ§Ã£o com pool opaco prÃ³prio e ciclo de vida por winsys. |
| `src/amd/vulkan/winsys/amdgpu/radv_amdgpu_cs.c` | 4 | Contabilidade de diagnÃ³stico e spans de submit prÃ³prios; seleÃ§Ã£o de BO local e retornos sÃ£o integraÃ§Ã£o Mesa/kernel. |
| `src/amd/vulkan/winsys/amdgpu/radv_amdgpu_winsys.c` | 0 | CriaÃ§Ã£o/fechamento/destruiÃ§Ã£o do pool prÃ³prio integrados ao winsys; pool global anterior removido. |
| `src/compiler/glsl/bc_decoder.glsl` | 0 | Shader removido; decoder C++/GLSL prÃ³prio. Tabelas derivadas do Mesa mantÃªm crÃ©ditos Intel; pack ASTC separado mantÃ©m crÃ©ditos Lee Gao. |
| `src/compiler/meson.build` | 0 | GeraÃ§Ã£o do shader BC anterior removida; novos alvos pertencem Ã  integraÃ§Ã£o RADV prÃ³pria. |
| `src/compiler/spirv/vtn_variables.c` | 2 | Tratamento prÃ³prio de passthrough com validaÃ§Ã£o de estÃ¡gio; enum SPIR-V Ã© contrato padrÃ£o. Capability correspondente habilitada no parser. |
| `src/util/disk_cache.h` | 0 | API herdada de diretÃ³rio removida; configuraÃ§Ã£o e snapshot sincronizado prÃ³prios. |
| `src/util/disk_cache_os.c` | 3 | DiretÃ³rio vem da polÃ­tica prÃ³pria; ativaÃ§Ã£o Android quando disponÃ­vel Ã© integraÃ§Ã£o com o cache Mesa preservada. |
| `src/util/os_misc.c` | 1 | Cache fixo anterior substituÃ­do por registros dinÃ¢micos sincronizados com resultados negativos e identidade da consulta. |
| `src/util/u_gralloc/meson.build` | 4 | CondiÃ§Ã£o de build seleciona o parser Samsung prÃ³prio; a flag nÃ£o Ã© o parser herdado. |
| `src/util/u_gralloc/u_gralloc_fallback.c` | 5 | Parser de handle substituÃ­do por quasar_android_layout, checando limites, planos e tamanho da alocaÃ§Ã£o; adaptaÃ§Ã£o de errno preservada. |
| `src/vulkan/runtime/vk_drm_syncobj.c` | 1 | Espera/disponibilidade para exportaÃ§Ã£o usa polÃ­tica prÃ³pria; teste de validade do fd Ã© interface POSIX. |
| `src/vulkan/runtime/vk_fence.c` | 0 | Spans prÃ³prios de espera, com relÃ³gio monotÃ´nico e guarda de regressÃ£o. |
| `src/vulkan/runtime/vk_graphics_state.c` | 0 | Estado de swizzle usa empacotamento e identidade prÃ³prios. |
| `src/vulkan/runtime/vk_graphics_state.h` | 0 | RepresentaÃ§Ã£o compacta prÃ³pria; VkViewportSwizzleNV continua sendo entrada Vulkan padrÃ£o. |
| `src/vulkan/runtime/vk_semaphore.c` | 0 | Spans prÃ³prios de espera substituem o profiling anterior. |
| `src/vulkan/vulkan-android.sym` | 3 | Os trÃªs nomes vk_icd* sÃ£o ABI obrigatÃ³ria do loader Vulkan; preservados. |
