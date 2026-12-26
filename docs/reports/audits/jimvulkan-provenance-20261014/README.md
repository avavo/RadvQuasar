# Proveniência JimVulkan no perfil atual — 14/10/2026

A comparação com o GitHub localizou **60 arquivos sem aviso explícito** contendo correspondências de alterações do snapshot de origem, além dos **seis arquivos com aviso explícito**. São **1.199 linhas de código correspondentes nos 60 arquivos**, e 2.662 nos 66 arquivos em conjunto. Esses números descrevem correspondências textuais do delta do port; não medem autoria exclusiva, arquivos inteiros, tamanho do binário ou custo de execução.

O primeiro commit de Jim é um snapshot que inclui código Mesa: sua API informa zero pais e 1.162.091 linhas adicionadas. Por isso, `git blame` sozinho atribuiria também a base Mesa ao autor do snapshot. A origem documentada do Quasar é [b14b877](https://github.com/JimVulkan/radv-xclipse/tree/b14b8774b8b139a6f11f0948e499ab8cef663d14), de 17/09/2026. O objeto da tag Mesa 26.2.1 e seu commit foram confirmados diretamente pelo remoto oficial do Mesa; o conteúdo foi baixado de um mirror GitHub fixado nesse mesmo commit.

[Inventário por arquivo, linha atual, linha de origem e contexto](public/provenance.json) · [Lista dos 60 arquivos](implicit-files.csv) · [Revisões e verificação do upstream](public/github-revisions.json).

A análise remove do conjunto atribuível o que já existia no Mesa 26.2.1. Depois cruza as adições e substituições remanescentes com as adições e substituições do perfil atual sobre a base Mesa `e1f3f372c4a661cd0e71a0cdafc4d469d56ecf35`. Conta apenas linhas com código, dentro de blocos idênticos com ao menos quatro linhas de contexto com código e 100 caracteres. Há um mapeamento explícito de `ac_titan_kmap.h` para `ac_mgfx2_kmap.h`; os demais caminhos usam o mesmo nome. Comentários e linhas vazias não entram na contagem.

Foram conferidas as 155 entradas do manifest e a integridade dos 41 inputs externos Quasar. A linhagem dos inputs externos não foi comparada nesta etapa. O snapshot posterior `a541db3` foi preservado como referência, mas não aumenta a contagem principal. O código atual de `main` não é usado para atribuir retroativamente mudanças à importação original.

Exemplos rastreados:

| Área | Origem fixada no GitHub | Linha atual | Evidência |
| --- | --- | --- | --- |
| Sincronização de fences | [vk_drm_syncobj.c:405](https://github.com/JimVulkan/radv-xclipse/blob/b14b8774b8b139a6f11f0948e499ab8cef663d14/src/vulkan/runtime/vk_drm_syncobj.c#L405) | L414 (`src/vulkan/runtime/vk_drm_syncobj.c:414`, fonte preparado local) | Espera no import de sync_file e recusa de exportação quando a fence não está materializada. |
| Guard de compilação ACO | [aco_interface.cpp:168](https://github.com/JimVulkan/radv-xclipse/blob/b14b8774b8b139a6f11f0948e499ab8cef663d14/src/amd/compiler/aco_interface.cpp#L168) | L168 (`src/amd/compiler/aco_interface.cpp:168`, fonte preparado local) | Os dois guards que respeitam no_delay_alu já existem no snapshot de origem. |
| Memória e instrumentação local | [radv_amdgpu_bo.c:47](https://github.com/JimVulkan/radv-xclipse/blob/b14b8774b8b139a6f11f0948e499ab8cef663d14/src/amd/vulkan/winsys/amdgpu/radv_amdgpu_bo.c#L47) | L48 (`src/amd/vulkan/winsys/amdgpu/radv_amdgpu_bo.c:48`, fonte preparado local) | Histograma de BOs, funções de buckets e outros trechos do winsys continuam. O destino dos logs foi substituído; estes contadores locais continuam herdados. |
| Gralloc Samsung | [u_gralloc_fallback.c:49](https://github.com/JimVulkan/radv-xclipse/blob/b14b8774b8b139a6f11f0948e499ab8cef663d14/src/util/u_gralloc/u_gralloc_fallback.c#L49) | L50 (`src/util/u_gralloc/u_gralloc_fallback.c:50`, fonte preparado local) | Layout do native_handle Samsung e parser de informações do buffer. |
| Importação Android | [radv_android.c:37](https://github.com/JimVulkan/radv-xclipse/blob/b14b8774b8b139a6f11f0948e499ab8cef663d14/src/amd/vulkan/radv_android.c#L37) | L34 (`src/amd/vulkan/radv_android.c:34`, fonte preparado local) | Derivação de stride de buffers Android. |
| Formatos BC | [radv_formats.c:279](https://github.com/JimVulkan/radv-xclipse/blob/b14b8774b8b139a6f11f0948e499ab8cef663d14/src/amd/vulkan/radv_formats.c#L279) | L304 (`src/amd/vulkan/radv_formats.c:304`, fonte preparado local) | Partes do roteamento de BC para formatos de emulação. |

A substituição dos seis módulos antigos de logs/profiling permanece confirmada. A análise encontrou também contadores e pontos de instrumentação herdados dentro de arquivos mistos: substituir a infraestrutura de diagnóstico não reescreveu cada trecho que a chama.

A contagem é um rastreamento textual conservador. Reescritas, movimentos entre arquivos, mudanças de identificadores e contribuições adotadas posteriormente podem escapar. Uma coincidência curta, como um include ou declaração, precisa de análise de contexto para atribuir autoria. Arquivos sem correspondência não passam automaticamente a ser próprios. Portanto, este relatório fornece trechos localizáveis e uma lista de candidatos para revisão; não certifica um total exaustivo de contribuição exclusiva de JimVulkan.

| Arquivo atual sem aviso explícito | Linhas correspondentes do delta de origem |
| --- | ---: |
| `src/amd/vulkan/winsys/amdgpu/radv_amdgpu_bo.c` | 205 |
| `src/amd/common/ac_gpu_info.c` | 154 |
| `src/amd/vulkan/radv_physical_device.c` | 142 |
| `src/amd/vulkan/radv_cmd_buffer.c` | 94 |
| `src/util/u_gralloc/u_gralloc_fallback.c` | 62 |
| `src/amd/common/ac_cmdbuf.c` | 59 |
| `src/amd/vulkan/radv_pipeline_graphics.c` | 48 |
| `src/amd/vulkan/radv_android.c` | 45 |
| `src/amd/vulkan/radv_queue.c` | 44 |
| `src/amd/vulkan/radv_image.c` | 43 |
| `src/util/os_misc.c` | 32 |
| `src/amd/vulkan/radv_shader.c` | 31 |
| `src/amd/vulkan/radv_formats.c` | 27 |
| `src/amd/vulkan/meta/radv_meta_copy.c` | 21 |
| `src/util/disk_cache_os.c` | 15 |
| `src/amd/vulkan/meson.build` | 14 |
| `src/amd/vulkan/winsys/amdgpu/radv_amdgpu_cs.c` | 13 |
| `src/amd/common/ac_cmdbuf.h` | 11 |
| `src/vulkan/runtime/vk_graphics_state.c` | 11 |
| `src/amd/common/ac_linux_drm.c` | 9 |
| `include/android_stub/sync/sync.h` | 7 |
| `src/amd/vulkan/radv_instance.c` | 7 |
| `src/vulkan/runtime/vk_drm_syncobj.c` | 7 |
| `src/amd/vulkan/tools/radv_debug_hang.c` | 6 |
| `src/amd/common/ac_descriptors.c` | 5 |
| `src/amd/vulkan/nir/radv_nir.h` | 5 |
| `src/amd/vulkan/radv_image_view.c` | 5 |
| `src/compiler/spirv/vtn_variables.c` | 5 |
| `src/amd/common/ac_shader_util.c` | 4 |
| `src/amd/compiler/aco_insert_NOPs.cpp` | 4 |
| `src/amd/vulkan/radv_shader.h` | 4 |
| `src/amd/vulkan/winsys/amdgpu/radv_amdgpu_bo.h` | 4 |
| `src/util/disk_cache.h` | 4 |
| `src/util/u_gralloc/meson.build` | 4 |
| `src/amd/compiler/aco_ir.h` | 3 |
| `src/amd/vulkan/meta/radv_meta.h` | 3 |
| `src/amd/vulkan/radv_device_memory.c` | 3 |
| `src/vulkan/vulkan-android.sym` | 3 |
| `src/amd/common/ac_gpu_info.h` | 2 |
| `src/amd/common/ac_surface.c` | 2 |
| `src/amd/compiler/aco_insert_waitcnt.cpp` | 2 |
| `src/amd/compiler/aco_interface.cpp` | 2 |
| `src/amd/compiler/aco_ir.cpp` | 2 |
| `src/amd/vulkan/nir/radv_nir_lower_descriptors.c` | 2 |
| `src/amd/vulkan/radv_device.c` | 2 |
| `src/amd/vulkan/radv_formats.h` | 2 |
| `src/amd/vulkan/radv_physical_device.h` | 2 |
| `src/amd/vulkan/radv_radeon_winsys.h` | 2 |
| `src/amd/vulkan/winsys/amdgpu/radv_amdgpu_winsys.c` | 2 |
| `src/vulkan/runtime/vk_fence.c` | 2 |
| `src/vulkan/runtime/vk_graphics_state.h` | 2 |
| `src/vulkan/runtime/vk_semaphore.c` | 2 |
| `src/amd/addrlib/src/amdgpu_asic_addr.h` | 1 |
| `src/amd/common/amd_family.c` | 1 |
| `src/amd/compiler/instruction_selection/aco_select_nir.cpp` | 1 |
| `src/amd/vulkan/meta/radv_meta.c` | 1 |
| `src/amd/vulkan/radv_buffer_view.c` | 1 |
| `src/amd/vulkan/radv_descriptors.h` | 1 |
| `src/amd/vulkan/radv_device.h` | 1 |
| `src/compiler/meson.build` | 1 |

Reprodução com o fonte materializado do perfil atual e sua build correspondente:

```powershell
python quasar/scripts/audit-jim-provenance.py `
  "$env:TEMP/quasar-external-refs/mesa263-quasar4-own-diag-20261014" `
  "$env:TEMP/quasar-jim-provenance-20261014" `
  reports/audits/jimvulkan-provenance-20261014 --fetch
```

O script baixa as referências fixadas se necessário, verifica os hashes dos três arquivos de origem, confere os arquivos extraídos, os 155 inputs Mesa e os 41 inputs externos, e reproduz `provenance.json`. Não altera o fonte do driver nem exige uma nova rodada de GPU para esta análise de proveniência.
