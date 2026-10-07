# Quasar v0.2.5 extensions250 — candidato

**Não é o perfil ativo.** Perf-restored continua sendo o controle Cuphead
validado. Composição: 0001–0029 + 0033–0044; 0030–0032/BCn/ASTC e addons
upload/draw fora. Preserva ID/nome e desempenho seguro.

ICD direto: **250 device extensions** pela contagem estática (226 do
extensions3 + 24 de 0043/0044), Vulkan 1.4. **Nada novo testado no
aparelho**: enumeração, APIs, Wrapper, Cuphead e FPS NOT TESTED.

Se um jogo quebrar: `RADV_XCLIPSE_DISABLE_EXTENSIONS=batch250` nas variáveis
de ambiente do contêiner, ou `setprop debug.radv_xclipse_noext batch250`,
volta à lista do extensions3; nomes individuais isolam a culpada. Suspeita
primeira em D3D11: `NV_descriptor_pool_overallocation`.

Arquivo em Downloads PC: `AMD_RADV_Quasar_v0.2.5_extensions250.zip`,
4.216.857 bytes, SHA256
`f90c25053cb23da7eaa8cf38ddfc15f2f39b0a10ac344338db4464d33b7393d7`.
SO 18.274.848 bytes, SHA256
`c56e98421e0c456e92e70089c1135c2366eeb44aa7bc140583d6f01baf63eb94`.
Três entradas: SO, meta e licença. Replay 41/121, build e host 138/138 PASS.

[Resultados e riscos](../../../data/devices/SM-S926B/2026-10-06-vulkan-extensions-250/RESULTS.md) ·
[Mecanismo de cada extensão](../../../quasar/radv-integration/mesa-26.3-devel/extensions-batch250-20261006/README.md) ·
[Contratos](../../../quasar/docs/vulkan-extensions.md).
