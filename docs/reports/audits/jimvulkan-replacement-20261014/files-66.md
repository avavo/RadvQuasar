# Revisão dos 66 arquivos

Os 66 receberam uma decisão. Não são 66 arquivos inteiros reescritos: o escopo também contém Mesa upstream, ABI, dados do hardware e workarounds curtos preservados explicitamente.

| Nº | Arquivo | Decisão | Linhas ainda coincidentes |
|---:|---|---|---:|
| 1 | `include/android_stub/sync/sync.h` | Stub Android idêntico ao upstream Mesa após normalizar LF; declaração sync_wait e macros ABI preservadas. | 7 |
| 2 | `src/amd/addrlib/src/amdgpu_asic_addr.h` | FAMILY_MGFX=0x93 é identificador exposto pelo kernel; constante preservada. | 1 |
| 3 | `src/amd/common/ac_cmdbuf.c` | Opções e tradução/política de registradores próprias; dumps herdados removidos. Emissão PM4 usa interfaces Mesa. | 4 |
| 4 | `src/amd/common/ac_cmdbuf.h` | Macros encaminham à tradução própria derivada do kernel Samsung; bits PM4 e assinatura de validação VA32 são interface preservada. | 3 |
| 5 | `src/amd/common/ac_descriptors.c` | Dumps removidos; seleção GFX11 e posições dos campos MSAA preservadas como compatibilidade do hardware híbrido, sem reivindicação de reescrita desses campos. | 5 |
| 6 | `src/amd/common/ac_gpu_info.c` | Detecção de modelo, permissões ISA e leitura numérica próprias. IDs, memória e seleção de layout permanecem como dados/requisitos do hardware. | 47 |
| 7 | `src/amd/common/ac_gpu_info.h` | Enum de modelo e desc_gfx_level são contratos entre módulos; política ISA substituída pelo contrato próprio. | 2 |
| 8 | `src/amd/common/ac_linux_drm.c` | Exportação usa quasar_sync_prepare_export; fallback limitado a EINVAL/EOPNOTSUPP, sem mudar o deadline. | 6 |
| 9 | `src/amd/common/ac_mgfx2_kmap.h` | Tabela herdada removida; 352 registros derivados do kernel Samsung em 162 intervalos e busca binária própria. | 0 |
| 10 | `src/amd/common/ac_shader_util.c` | GLC/DLC nas operações coerentes GFX10 preservados como regra de coerência e codificação do hardware. | 4 |
| 11 | `src/amd/common/ac_surface.c` | Regra de CMASK para MSAA no núcleo híbrido preservada por compatibilidade do hardware. | 2 |
| 12 | `src/amd/common/amd_family.c` | gfx1100 é o nome do alvo ISA; dado preservado. | 1 |
| 13 | `src/amd/compiler/aco_insert_NOPs.cpp` | Workaround curto NSA_MIMG/s_nop no fim do bloco preservado; quatro linhas coincidentes continuam declaradas, sem reivindicar sua reescrita. | 4 |
| 14 | `src/amd/compiler/aco_insert_waitcnt.cpp` | Decisões de mensagens/temporização usam quasar_isa_policy; retorno e integração ACO são infraestrutura Mesa. | 1 |
| 15 | `src/amd/compiler/aco_interface.cpp` | Permissões ACO usam contrato ISA próprio no lugar dos booleanos herdados. | 0 |
| 16 | `src/amd/compiler/aco_ir.cpp` | Representação e consultas de permissões do programa usam contrato ISA próprio. | 0 |
| 17 | `src/amd/compiler/aco_ir.h` | Representação anterior de permissões substituída pelo contrato próprio; IR Mesa preservada. | 0 |
| 18 | `src/amd/compiler/instruction_selection/aco_select_nir.cpp` | Única coincidência é include ac_shader_util.h; interface de seleção NIR/ACO mantida. | 1 |
| 19 | `src/amd/vulkan/meson.build` | Alvos herdados NIR/BC removidos; compila módulos próprios e sete variantes do shader BC. | 0 |
| 20 | `src/amd/vulkan/meta/radv_meta.c` | Finalização do decoder antigo removida; pipelines próprios usam o ciclo de vida de objetos meta Mesa. | 0 |
| 21 | `src/amd/vulkan/meta/radv_meta.h` | Histograma e API BC herdados removidos; APIs próprias para decode e conclusão de upload. | 0 |
| 22 | `src/amd/vulkan/meta/radv_meta_bc_decode.c` | Arquivo removido; quasar_meta_bc.c usa duas bindings, sete destinos tipados e nenhum histograma global. | 0 |
| 23 | `src/amd/vulkan/meta/radv_meta_copy.c` | Rotas de upload/cópia chamam decoder e conclusão próprios; estruturas VkImageSubresource e seleção ASTC/BC são integração preservada. | 11 |
| 24 | `src/amd/vulkan/nir/radv_nir.h` | Protótipos dos três passes herdados removidos; consumidores usam módulo raster próprio. | 0 |
| 25 | `src/amd/vulkan/nir/radv_nir_lower_descriptors.c` | Campo/cópia de desc_gfx_level transportam o layout de hardware para NIR; interface preservada. | 2 |
| 26 | `src/amd/vulkan/nir/radv_nir_lower_passthrough_gs.c` | Arquivo removido; novo pass em quasar_nir_raster.c clona metadados e calcula limites por primitiva. | 0 |
| 27 | `src/amd/vulkan/nir/radv_nir_lower_viewport_mask.c` | Arquivo removido; resolução própria da máscara, incluindo índice dinâmico. Limitação conhecida de broadcast múltiplo permanece. | 0 |
| 28 | `src/amd/vulkan/nir/radv_nir_lower_viewport_swizzle.c` | Arquivo removido; novo pass com saídas temporárias e commit no fim do estágio/emissão, preservando atualizações parciais. | 0 |
| 29 | `src/amd/vulkan/radv_android.c` | Inferência validada de stride própria; adaptador linear refeito e limitado a formatos de bloco 1x1. Estruturas e release comum do Vulkan mantidos. | 13 |
| 30 | `src/amd/vulkan/radv_buffer_view.c` | Chamada Mesa usa desc_gfx_level para respeitar o layout real dos descritores; interface preservada. | 1 |
| 31 | `src/amd/vulkan/radv_cmd_buffer.c` | Opções próprias, dumps por draw removidos e drenagem BC própria sem contadores globais. Endereços PM4 e workarounds de flush preservados. | 24 |
| 32 | `src/amd/vulkan/radv_descriptors.h` | Construção de descritores usa interface Mesa e layout real do hardware; chamada preservada. | 1 |
| 33 | `src/amd/vulkan/radv_device.c` | gfx11_isa transporta a geração ISA para compilação; adaptação de configuração preservada. | 2 |
| 34 | `src/amd/vulkan/radv_device.h` | Integração atualizada para diagnóstico/configuração próprios; detector não retém delta textual. | 0 |
| 35 | `src/amd/vulkan/radv_device_memory.c` | Dump de alocação herdado removido; alocador Mesa e flags do kernel preservados. | 0 |
| 36 | `src/amd/vulkan/radv_formats.c` | Mapeamento BC usa quasar_bc_format. Capacidades Vulkan/ETC2 e restrições linear/buffer preservadas para os caminhos realmente implementados. | 15 |
| 37 | `src/amd/vulkan/radv_formats.h` | Protótipos ASTC/ETC2 são interface entre módulos; mantidos. | 2 |
| 38 | `src/amd/vulkan/radv_image.c` | Dumps removidos; destinos BC próprios. Guarda de metadados em imagem linear e restrição FMASK preservadas por compatibilidade Android/hardware. | 8 |
| 39 | `src/amd/vulkan/radv_image_view.c` | Valores/layout FMASK do hardware híbrido e chamadas Mesa de construção de descritor preservados. | 5 |
| 40 | `src/amd/vulkan/radv_instance.c` | Anúncio estático herdado de primeira entrada removido; restam includes triviais coincidentes. | 2 |
| 41 | `src/amd/vulkan/radv_physical_device.c` | Coleta/hash de opções e escolha de cache próprias. Alias de heap usa operação própria com verificação de capacidade e cópia de tipos reais. Capacidades Vulkan e adaptação UMA preservadas. | 32 |
| 42 | `src/amd/vulkan/radv_physical_device.h` | Estado de formato nativo e índice de heap são interfaces usadas pelas novas implementações. | 2 |
| 43 | `src/amd/vulkan/radv_pipeline_graphics.c` | Orquestração própria dos passes raster, limpeza SSA após swizzle e medição de pipeline com guarda de relógio; blocos anteriores removidos. | 0 |
| 44 | `src/amd/vulkan/radv_queue.c` | Parsing/cache de opções e diagnóstico substituídos; preamble e reset CP_PERFMON preservados como programação do hardware. | 11 |
| 45 | `src/amd/vulkan/radv_radeon_winsys.h` | Bit cacheable e marca imported são contratos de propriedade usados pelo pool novo; declarações preservadas. | 2 |
| 46 | `src/amd/vulkan/radv_shader.c` | Pass passthrough, permissões ISA e parsing de overrides próprios; alvo GFX11 e restrição NGG mantidos por requisito do hardware. | 4 |
| 47 | `src/amd/vulkan/radv_shader.h` | Chave de viewport usa empacotamento próprio: 16 seletores de 16 bits, no lugar da representação anterior. | 0 |
| 48 | `src/amd/vulkan/tools/radv_debug_hang.c` | Override de diretório refeito com detecção de truncamento e rejeição de caminho vazio; fallback upstream mantido. | 0 |
| 49 | `src/amd/vulkan/winsys/amdgpu/radv_amdgpu_bo.c` | Pool próprio por winsys, orçamento e concorrência controlados, fechamento e guarda de memória próprios. Flags/importação/domínios preservados como adaptação do kernel. | 23 |
| 50 | `src/amd/vulkan/winsys/amdgpu/radv_amdgpu_bo.h` | Integração com pool opaco próprio e ciclo de vida por winsys. | 0 |
| 51 | `src/amd/vulkan/winsys/amdgpu/radv_amdgpu_cs.c` | Contabilidade de diagnóstico e spans de submit próprios; seleção de BO local e retornos são integração Mesa/kernel. | 4 |
| 52 | `src/amd/vulkan/winsys/amdgpu/radv_amdgpu_winsys.c` | Criação/fechamento/destruição do pool próprio integrados ao winsys; pool global anterior removido. | 0 |
| 53 | `src/compiler/glsl/bc_decoder.glsl` | Shader removido; decoder C++/GLSL próprio. Tabelas derivadas do Mesa mantêm créditos Intel; pack ASTC separado mantém créditos Lee Gao. | 0 |
| 54 | `src/compiler/meson.build` | Geração do shader BC anterior removida; novos alvos pertencem à integração RADV própria. | 0 |
| 55 | `src/compiler/spirv/vtn_variables.c` | Tratamento próprio de passthrough com validação de estágio; enum SPIR-V é contrato padrão. Capability correspondente habilitada no parser. | 2 |
| 56 | `src/util/disk_cache.h` | API herdada de diretório removida; configuração e snapshot sincronizado próprios. | 0 |
| 57 | `src/util/disk_cache_os.c` | Diretório vem da política própria; ativação Android quando disponível é integração com o cache Mesa preservada. | 3 |
| 58 | `src/util/os_misc.c` | Cache fixo anterior substituído por registros dinâmicos sincronizados com resultados negativos e identidade da consulta. | 1 |
| 59 | `src/util/u_gralloc/meson.build` | Condição de build seleciona o parser Samsung próprio; a flag não é o parser herdado. | 4 |
| 60 | `src/util/u_gralloc/u_gralloc_fallback.c` | Parser de handle substituído por quasar_android_layout, checando limites, planos e tamanho da alocação; adaptação de errno preservada. | 5 |
| 61 | `src/vulkan/runtime/vk_drm_syncobj.c` | Espera/disponibilidade para exportação usa política própria; teste de validade do fd é interface POSIX. | 1 |
| 62 | `src/vulkan/runtime/vk_fence.c` | Spans próprios de espera, com relógio monotônico e guarda de regressão. | 0 |
| 63 | `src/vulkan/runtime/vk_graphics_state.c` | Estado de swizzle usa empacotamento e identidade próprios. | 0 |
| 64 | `src/vulkan/runtime/vk_graphics_state.h` | Representação compacta própria; VkViewportSwizzleNV continua sendo entrada Vulkan padrão. | 0 |
| 65 | `src/vulkan/runtime/vk_semaphore.c` | Spans próprios de espera substituem o profiling anterior. | 0 |
| 66 | `src/vulkan/vulkan-android.sym` | Os três nomes vk_icd* são ABI obrigatória do loader Vulkan; preservados. | 3 |
