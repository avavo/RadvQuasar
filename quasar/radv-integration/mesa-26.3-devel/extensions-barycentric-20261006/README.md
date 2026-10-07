# 0042 — alias NV de fragment barycentric no 940

Extensão legada NV acrescentada sobre o KHR já anunciado, limitada ao
Xclipse 940/GFX10_3+. [Khronos: a funcionalidade NV foi promovida integralmente
ao KHR](https://docs.vulkan.org/refpages/latest/refpages/source/VK_NV_fragment_shader_barycentric.html).

O patch muda uma única expressão em `radv_physical_device.c`. Struct/sType
da feature são aliases; SPIR-V/NIR e o lowering existente são compartilhados.
Não muda ACO, ISA, descriptors, estado gráfico, sincronização ou BCn/ASTC.

PROVEN GPU nos controles diretos do S926B: stock/KHR, perf-restored/KHR,
extensions3/KHR e extensions3/NV. Quatro modos, 1024 pixels por execução,
wrong=0, guards=0, contadores GPU estáveis. Oracle analítico independente;
isso ainda não afirma readbacks byte-exatos entre drivers.

O shader usa W=1/2/4 para distinguir perspectiva de no-perspective, testa
interpolação per-vertex manual e acesso dinâmico ao array. Fences limitadas
a cinco segundos; runner interrompe se erros GPU aumentarem e recusa jogo
aberto. A execução NV pelo Wrapper, comparação completa e Cuphead final
ficaram pendentes quando o ADB desconectou.

Perfil candidato `extensions3`: perf-restored + 0040/0041/0042,
**39 patches/114 arquivos**, replay/build PASS. Baseline ativo inalterado.
[Resultados](../../../../data/devices/SM-S926B/2026-10-06-vulkan-extensions-37/RESULTS.md) ·
[Pacote](../../../../packages/quasar940-adrenotools/extensions3/README.md).
