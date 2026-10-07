# Extensões / extensions250 — 2026-10-06

Pedido: acrescentar extensões até **250**, sem ADB, aceitando que algumas
possam falhar por não terem sido testadas. **Alvo atingido no fonte:**
ICD direto 226 → **250** device extensions. Contagem estática, não medida.

**extensions250 = perf-restored + 0040–0044**, 41 patches/121 arquivos,
replay PASS. Perf-restored continua o perfil ativo; 0030–0032/BCn/ASTC fora.

| Verificação | Resultado / limite |
| --- | --- |
| Contagem | 226 medidos (extensions3) + 3 (0043) + 21 (0044) = 250; [lista esperada](expected-direct-extensions250.json). Todas condicionadas a `AC_XCLIPSE_940`; RT já ativo no 940 |
| Replay | `--profile extensions250`: 41 patches, 121 arquivos idênticos à árvore compilada. [Replay](replay-extensions250.json) |
| Build Android | NDK r29, `libvulkan_radeon.so` sem erro nem warning nos arquivos tocados |
| Host | 138/138 PASS = 128 anteriores + 10 novos (`test_extensions250.py`). [Log](raw/all-host-regression250.log). Não é CTS nem GPU |
| Binário | Strings das novas extensões, `batch250` e `debug.radv_xclipse_noext` presentes no SO |
| Aparelho | **NOT TESTED**: enumeração, APIs, shaders, Wrapper, Cuphead, RDR2 |

Pacote em Downloads **PC**, não enviado ao celular:
`AMD_RADV_Quasar_v0.2.5_extensions250.zip`, 4.216.857 bytes, SHA256
`f90c25053cb23da7eaa8cf38ddfc15f2f39b0a10ac344338db4464d33b7393d7`.
SO strip 18.274.848 bytes, SHA256
`c56e98421e0c456e92e70089c1135c2366eeb44aa7bc140583d6f01baf63eb94`.
[Manifest](package-extensions250-manifest.json).

## As 24 novas

0043 (memória/descriptors): VALVE_buffer_device_address_allocation_alignment,
VALVE_descriptor_set_host_mapping, NV_descriptor_pool_overallocation.
O README do 0043 descreve sondas no aparelho na sessão anterior, mas esses
logs **não estão no repositório**: tratar 0043 como NOT PROVEN aqui.

0044: KHR_pipeline_library_group_handles, EXT_frame_boundary,
EXT_image_tiling_control, EXT_subpass_merge_feedback,
EXT_vertex_attribute_robustness, EXT_shader_subgroup_partitioned,
AMD_rasterization_order, AMD_pipeline_compiler_control, AMD_shader_info,
AMD_shader_fragment_mask, IMG_filter_linear_2d, MSFT_layered_driver,
QCOM_render_pass_store_ops, SEC_amigo_profiling,
SEC_pipeline_cache_incremental_mode, SEC_throttle_hint,
NV_copy_memory_indirect, NV_dedicated_allocation,
NV_dedicated_allocation_image_aliasing, NV_linear_color_attachment,
NV_shader_subgroup_partitioned. Mecanismo de cada uma:
[README do 0044](../../../../quasar/radv-integration/mesa-26.3-devel/extensions-batch250-20261006/README.md).

## Onde pode falhar primeiro

| Risco | Por quê | Teste quando o ADB voltar |
| --- | --- | --- |
| NV_descriptor_pool_overallocation | DXVK a usa em jogos D3D11 sem descriptor buffer; muda o caminho de pools do Cuphead | Cuphead título/tutorial; se quebrar, `RADV_XCLIPSE_DISABLE_EXTENSIONS=NV_descriptor_pool_overallocation` |
| VALVE_descriptor_set_host_mapping / BDA alignment | vkd3d-proton (DX12) usa ambas | Um título DX12 |
| NV/EXT_shader_subgroup_partitioned | Lowering novo em shaders; vkd3d-proton usa em WaveMatch/WaveMultiPrefix | Sonda com partições e NaN/±0 |
| SEC_pipeline_cache_incremental_mode | Só ativo se o app habilitar; muda o que GetPipelineCacheData devolve | Sonda de duas chamadas |
| Restantes | Dicas, aliases e bits de formato; não alteram caminhos existentes | Enumeração 250 + APIs |

Se algo quebrar e a causa não for óbvia: `RADV_XCLIPSE_DISABLE_EXTENSIONS=batch250`
(ou `setprop debug.radv_xclipse_noext batch250`) volta à lista do extensions3
sem trocar o pacote; depois reativar por nome para isolar. Esse knob esconde
nomes, não desfaz o código: ficam os bits informativos (formato, subgroup
PARTITIONED, `underlyingAPI`) e a ordem estrita; os caminhos novos só agem
quando o app usa as structs/opcodes da extensão.

## Raciocínio que não se repete

O rascunho não salvo da sessão anterior não compilava (4 erros) e expunha
NV_raw_access_chains: DXVK 2.7.1 a usa em **todo** SSBO D3D11 quando
`shaderRawAccessChains` existe. Retirada; SEC_amigo_profiling entrou no lugar
para fechar 250. O `%TEMP%` perdeu os fontes extraídos de libdrm/expat/zlib
(limpeza automática do Windows apaga arquivos com mtime antigo); foram
reextraídos do `packagecache` local e tocados. Repetir isso se o meson
reclamar de subproject sem `meson.build`.
