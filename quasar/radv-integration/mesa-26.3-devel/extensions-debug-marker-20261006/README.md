# 0040 — debug marker no Xclipse 940

Candidato de 2026-10-06, sobre **perf-restored**, sem reintroduzir 0030–0032.
A única alteração do Mesa é a condição de anúncio de `VK_EXT_debug_marker`
em `radv_physical_device.c`. Outros modelos preservam o gate RGP original.

O runtime já implementa os cinco entrypoints em `vk_debug_utils.c`, com
fallback no dispatch comum. O patch não liga RGP/SQTT nem modifica PM4,
shaders, samplers, formatos, BCn, cache ou sincronização. Tags/marcadores
são recursos de ferramentas de debug; não prometem ganho de FPS.
[Contrato Khronos](https://docs.vulkan.org/refpages/latest/refpages/source/VK_EXT_debug_marker.html).

**PROVEN no contrato CPU/API:** controle negativo perf-restored rejeita
criação de device com a extensão; candidato aceita. No S926B, direto e via
Wrapper: 32 nomes, 32 tags e 64 gravações primary/secondary, com marcadores
aninhados, insert/end e reset. Dependência `VK_EXT_debug_report` habilitada.
Nenhum submit GPU. RGP/SQTT não validados nem habilitados por este patch.

O perfil `extensions1` reproduz apenas este acréscimo (37 patches/113 arquivos).
A primeira entrega conjunta foi `extensions2`, incluindo também 0041;
o [candidato seguinte extensions3](../../../../packages/quasar940-adrenotools/extensions3/README.md)
acrescenta 0042. O default/ativo continua perf-restored. Provas desta API
foram no extensions2; reexecução final e jogos NOT TESTED.
[Evidência conjunta e limites da regressão](../../../../data/devices/SM-S926B/2026-10-06-vulkan-extensions-37/RESULTS.md).
