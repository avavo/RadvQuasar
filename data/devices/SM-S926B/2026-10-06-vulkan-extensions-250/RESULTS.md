# Extensões / extensions250 — 2026-10-06

Pedido: acrescentar extensões até **250**. Construído sem ADB; com o ADB de
volta, **validado no S926B** no mesmo dia. Perf-restored continua o perfil
ativo; extensions250 é candidato. 0030–0032/BCn/ASTC fora.

**extensions250 = perf-restored + 0040–0044**, 41 patches/121 arquivos,
replay PASS. SO do aparelho = SO do pacote (SHA256 `c56e9842…eb94`).

| Verificação no aparelho | Resultado |
| --- | --- |
| Enumeração ICD direto | **250 device**, 8 instance, API 1.4.363; nomes = [lista esperada](expected-direct-extensions250.json). [Delta](delta-direct-extensions250.json) vs extensions3: só as 24 novas + 14 features novas; nenhum campo antigo mudou |
| Enumeração via Wrapper do Winlator | **227 device** (perf-restored no mesmo método: 207, igual à medição anterior). 17 das 24 novas passam; 7 são filtradas pelo registry do Wrapper |
| Sonda nova 0044, direto (`vk-batch250-probe all`) | PASS: partitioned na GPU (wave64, 443 lanes ativas, chaves escalar/float com NaN e ±0/uvec2/bool, 6 operações), fragment mask (máscara identidade, fetch = texelFetch), shader info (estatísticas, binário, truncado = INCOMPLETE, disassembly), cache incremental SEC, merge feedback + store op QCOM, tiling control (MIN_SIZE → blocos 4 KiB, 6 roundtrips exatos), alocação dedicada NV + aliasing, dicas de submit. 682.298 checagens, 13 submits |
| Mesma sonda pelo Wrapper | PASS nas 17 que passam. O Wrapper devolve `subgroupSupportedOperations=0` no struct legado, então o bit PARTITIONED não chega ao app (vkd3d-proton simplesmente não usa); o shader roda mesmo assim |
| Todas habilitadas de uma vez | Device criado com 249 extensões (todas menos a interface privada Android); entrypoints novos resolvem |
| Sondas anteriores no extensions250 | debug-marker e pipeline-properties PASS (zero submits); barycentric NV/KHR PASS na GPU; 0043 alinhamento/descriptors e cópia indireta NV PASS na GPU, direto e (descriptors/cópia) pelo Wrapper |
| Regressão gráfica | 57 cenas × 2 builds: **220/220 readbacks idênticos byte a byte** perf-restored × extensions250; cinco SKIP iguais (D24, MSAA 8x). [Relatório](scenes-perf-restored-vs-extensions250.md) |
| Knob | `batch250` → 226 (lista do extensions3); por nome → some exatamente o nomeado; via `setprop` idem; limpo → 250. `batch250 EXT_debug_marker EXT_pipeline_properties NV_fragment_shader_barycentric` → **223, idêntica ao perf-restored** |
| Contadores de GPU | Inalterados antes/depois de toda execução; nenhum jogo aberto |
| Host | 141/141 PASS (128 anteriores + 13 de `test_extensions250.py`) |

**Não testado:** jogos (Cuphead, RDR2, DX12), FPS, CTS. Sondas não são jogos.

Pacote em Downloads do PC: `AMD_RADV_Quasar_v0.2.5_extensions250.zip`,
4.216.931 bytes, SHA256
`1c324f87f43ae444c8ab96678f48a6f329f96f11374b3f6d687ae37e521955ee`.
SO strip 18.274.848 bytes, SHA256
`c56e98421e0c456e92e70089c1135c2366eeb44aa7bc140583d6f01baf63eb94`.
[Manifest](package-extensions250-manifest.json). Reempacotado depois da validação só para
corrigir a descrição do `meta.json`; o SO é o mesmo testado. O ZIP anterior
(`f90c2505…`, descrição "not device-tested") foi substituído no PC e no celular.

## As 24 novas e a rota Wrapper

| Patch | Passam pelo Wrapper | Filtradas pelo Wrapper |
| --- | --- | --- |
| 0043 | VALVE_descriptor_set_host_mapping, NV_descriptor_pool_overallocation | VALVE_buffer_device_address_allocation_alignment |
| 0044 | EXT_frame_boundary, EXT_subpass_merge_feedback, EXT_vertex_attribute_robustness, AMD_rasterization_order, AMD_pipeline_compiler_control, AMD_shader_info, AMD_shader_fragment_mask, MSFT_layered_driver, QCOM_render_pass_store_ops, SEC_amigo_profiling, NV_copy_memory_indirect, NV_dedicated_allocation, NV_dedicated_allocation_image_aliasing, NV_linear_color_attachment, NV_shader_subgroup_partitioned | KHR_pipeline_library_group_handles, EXT_image_tiling_control, EXT_shader_subgroup_partitioned, IMG_filter_linear_2d, SEC_pipeline_cache_incremental_mode, SEC_throttle_hint |

Filtradas = o Wrapper instalado não conhece esses nomes; continuam no ICD
direto (adrenotools/apps que carregam o driver sem o Wrapper).
Mecanismo de cada extensão:
[README do 0044](../../../../quasar/radv-integration/mesa-26.3-devel/extensions-batch250-20261006/README.md).

## Bloodborne / Bachata-S4 (relato do usuário: extensions2 não abre)

Bachata-S4 não está instalado neste S926B (nem na Pasta Segura): sem log.
Extensions2 = perf-restored + apenas o anúncio de EXT_debug_marker e
EXT_pipeline_properties + feature `pipelinePropertiesIdentifier`. O
`vk_instance.cpp` do shadPS4 não consulta nenhuma das duas; o driver só
muda comportamento se o app as usar. Causa **OPEN**. A/B sem trocar pacote,
com o extensions250 instalado no emulador:
`setprop debug.radv_xclipse_noext "batch250 EXT_debug_marker EXT_pipeline_properties NV_fragment_shader_barycentric"`
dá a lista exata do perf-restored. Se ainda não abrir, a causa não é a
lista de extensões; precisa do log de sessão do Bachata.

## Onde pode falhar primeiro em jogos

| Risco | Por quê |
| --- | --- |
| NV_descriptor_pool_overallocation | DXVK a usa em D3D11 quando não usa descriptor buffer |
| VALVE_descriptor_set_host_mapping | vkd3d-proton (DX12) |
| NV_shader_subgroup_partitioned | vkd3d-proton só usa com o bit PARTITIONED, que o Wrapper zera; risco baixo pelo Winlator |

O 0043 tinha README citando execuções da sessão anterior sem logs no
repositório; agora há logs desta rodada (`raw/mem-*.log`).

## Reprodução

Sondas em `cache/quasar-ext250-20261006-01` do app Winlator (`run-as`).
`run-extension-batch250-device.sh <saída>` roda a sonda nova direto,
enable-all e via Wrapper (`run-extension-wrapper.sh`), recusando jogos
abertos e parando se os contadores de GPU mudarem.
`run-extension-scenes-device.sh <saída> perf-restored extensions250`
roda as 57 cenas; comparar com `compare-scenes.py`.
`vk-batch250-probe` e shaders `batch250-*.comp`: NDK r29/android34,
`-std=gnu11 -Wall -Wextra -Werror`, include do Mesa pinado, `-ldl -lm`;
glslang `-V --target-env vulkan1.2`.

O `%TEMP%` perdeu os fontes extraídos de libdrm/expat/zlib (limpeza
automática do Windows apaga mtimes antigos); reextraídos do `packagecache`
local. O rascunho não salvo da sessão anterior não compilava e expunha
NV_raw_access_chains (DXVK 2.7.1 a usa em todo SSBO D3D11): retirada.
