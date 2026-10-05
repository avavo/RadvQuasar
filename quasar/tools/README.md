# Probes e ferramentas

Código dos programas; resultados ficam em `data/devices/`. Compilar não prova GPU.

| Grupo | Papel |
| --- | --- |
| sgpu-*.c / xclipse-sgpu-probe.c | UAPI, BO/VA, submit/fence e clientes compute |
| vk-*.c | Harness Vulkan de scenes, imagens, descriptors, compute, vertex e memória |
| radv-icd-probe.c | Carregamento/propriedades do ICD |
| android-amdgpu-ib-capture.c / sgpu-capture-ioctl.c | Captura/interposição, potencialmente privada |
| *.py | Análise offline |
| vk-geom-probe.c | Dez casos XFB/GS/tessellation/DrawAuto/queries do 0025; geom2 10/10, jogos locais não testados nesta rodada |
| vk-capabilities-probe.c | Consulta API/UUID/lista de extensões no ICD ou loader; contrato de 227, sem submit GPU |
| vk-bcn-pattern-probe.c | Blocos BC, RGB/RGBA/sRGB, padding/mips/offset/tiny e uploads legacy/core/KHR; gabarito CPU não é oracle exato do BC1–BC3 Samsung |

Cuphead: [probe A8](vk-a8-probe.c), [shader](../tests/graphics/scenes/a8pat.frag),
[addon visual1](../radv-integration/mesa-26.3-devel/cuphead-visual1-20261003/README.md).
Código da investigação preservado; resolução no
[visual5/0024](../../data/devices/SM-S926B/2026-10-03-cuphead-bcn-layer-14/RESULTS.md).

Geometria: [fechamento 0025 e capacidades](../../data/devices/SM-S926B/2026-10-04-geometry-0025-closure-16/RESULTS.md),
[shaders](../tests/graphics/geom/). A captura AMDGPU agora indexa BO por
`(fd, handle)` e resolve reutilização de mmap; não é um rastreador completo
de lifetime. O disassembler `gfx11-disasm.py` é exploratório/parcial.

BC1–BC3: [120 pares exatos com camada original e limites](../../data/devices/SM-S926B/2026-10-04-bcn-native-closure-18/RESULTS.md).
O helper `vk-bcn-state.inc`/`bcn-state.comp` testa preservação de estado na
camada experimental; não valida jogos nem o restante do descriptor ABI.

Caminhos C mantidos porque probes incluem uns aos outros e manifests/scripts
referenciam os nomes. [Scripts](../scripts/README.md), [estado](../../docs/current-status.md).
