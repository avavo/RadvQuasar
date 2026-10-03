# Probes e ferramentas

Código dos programas; resultados ficam em `data/devices/`. Compilar não prova GPU.

| Grupo | Papel |
| --- | --- |
| sgpu-*.c / xclipse-sgpu-probe.c | UAPI, BO/VA, submit/fence e clientes compute |
| vk-*.c | Harness Vulkan de scenes, imagens, descriptors, compute, vertex e memória |
| radv-icd-probe.c | Carregamento/propriedades do ICD |
| android-amdgpu-ib-capture.c / sgpu-capture-ioctl.c | Captura/interposição, potencialmente privada |
| *.py | Análise offline |

Cuphead: [probe A8](vk-a8-probe.c), [shader](../tests/graphics/scenes/a8pat.frag),
[addon visual1](../radv-integration/mesa-26.3-devel/cuphead-visual1-20261003/README.md).
Código da sessão preservado, sem correção nova do oracle R8 ou teste GPU aqui.

Caminhos C mantidos porque probes incluem uns aos outros e manifests/scripts
referenciam os nomes. [Scripts](../scripts/README.md), [estado](../../docs/current-status.md).
