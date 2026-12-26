# Probes e ferramentas

Paridade 14/10: `vk-parity-probe.c` cobre filas, proteção, matrizes e GPA; `vk-present-parity-probe.c` usa BufferQueue/AImageReader; `vk-unified-layouts-probe.c` cobre sete casos; `sgpu-secure-heap-probe.c` verifica recusa de mmap sem GPU. `build-parity-probes.py` fixa fontes, compilador e outputs. [Resultados e limites](../../data/devices/SM-S926B/2026-10-14-parity-final/README.md).

[`vk-dxvk-vkd3d-capabilities.c`](vk-dxvk-vkd3d-capabilities.c) verifica requisitos obrigatórios de dispositivo de DXVK 3.2.1 e VKD3D-Proton 3.2 contra o loader ou uma HAL Android carregada diretamente; não executa APIs D3D nem jogos. [Medições no SM-S926B e limites](../../data/devices/SM-S926B/2026-12-13-dxvk-vkd3d-compatibility/README.md); [análise e seleção do perfil Winlator](../docs/dxvk-vkd3d-compatibilidade.md).

Addons upload/draw retirados da build por pedido do usuário em 06/10.
Sondas preservam a reprodução histórica; não executá-las com jogo aberto.
Perfil [perf-restored](../../packages/quasar940-adrenotools/perf-restored/README.md):
desempenho/identidade mantidos, BCn/ASTC recentes fora. Título do Cuphead limpo
confirmado; rollback29 FAIL visual relatado. Não é prova causal de FPS/ISA.

Código dos programas; resultados ficam em `data/devices/`. Compilar não prova GPU.

| Grupo | Papel |
| --- | --- |
| sgpu-*.c / xclipse-sgpu-probe.c | UAPI, BO/VA, submit/fence e clientes compute |
| vk-*.c | Harness Vulkan de scenes, imagens, descriptors, compute, vertex e memória |
| radv-icd-probe.c | Carregamento/propriedades do ICD |
| vk-capability-audit.c | Enumeração/campos do registry pinado no ICD ou loader, sem CreateDevice/submit; anúncio não é execução |
| vk-debug-marker-probe.c | Cinco APIs de nomes/tags/regiões, primary/secondary/reset e controle negativo; zero submits |
| vk-pipeline-properties-probe.c | 32 pipelines de quatro tipos e 4096 consultas concorrentes/guards; criação RT não prova execução RT; zero submits |
| vk-extension-memory-probe.c | Sondas do 0043: alinhamento BDA, host mapping e pools overallocation com guards; logs de execução não estão no repositório |
| vk-batch250-probe.c | Lote 0044: partitioned (oracle CPU, NaN/±0, lanes inativas), fragment mask, shader info, cache incremental, merge feedback, tiling, dedicada NV, dicas de submit; modos all/enable-all/wrapper; não é CTS nem jogo |
| vk-barycentric-probe.c | NV/KHR, quatro modos de interpolação, oracle CPU analítico e guards; compile-only ou GPU bounded; não valida jogos |
| bcn-layer-name-probe.c | Chama o predicado de identificação Xclipse da biblioteca BCn instalada via dlsym; não carrega ICD nem submete GPU |
| android-amdgpu-ib-capture.c / sgpu-capture-ioctl.c | Captura/interposição, potencialmente privada |
| *.py | Análise offline |
| vk-geom-probe.c | Dez casos XFB/GS/tessellation/DrawAuto/queries do 0025 (geom2 10/10); `fs_scratch`/`scratch_waves` do 0026; `copy_barrier` do 0027 (cópia CP DMA + barreira + draw por N s) |
| vk-capabilities-probe.c | Consulta API/UUID/lista de extensões no ICD ou loader; contrato de 227, sem submit GPU |
| vk-stall-probe.c | Controles de fence; `compile` inspeciona pipeline sem submit. `capture`/`capture-compute` exigem bloqueador de CS; `grow` suspenso após reboot sem resultado |
| vk-bcn-pattern-probe.c | BCn, offsets/mips, image/block copies, arrays/3D/swizzle, float HDR/SNORM e estado; uploads legacy/core/KHR. BC1–BC3 exigem referência Samsung exata; CPU é oracle dos emulados. Variante cuphead 1024×512 aceita input privado BC3 de tamanho exato e opt-in BCN_UPLOAD_QUEUE=compute com ownership/semaphore |
| vk-astc-probe.c | Sampling ASTC 4×4 UNORM de 512 blocos contra readback Arm; compilado, ainda não executado no 940 |
| vk-bcn-bench.inc | Timestamps GPU: 64 uploads aquecidos ou 256 draws em tiles; mede CPU record/wait separadamente, verifica pixels/guards, não extrapola FPS |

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

`SGPU_CAPTURE_BLOCK_CS=1` no `sgpu-capture-ioctl.c` recusa CS antes do ioctl
do kernel. Apenas para o probe controlado, nunca injetar no jogo: a recusa
é deliberada e não um VkResult real do RDR2. Sem a variável, preserva o
retorno/errno original. [Evidência e limites](../../data/devices/SM-S926B/2026-10-05-rdr2-sync-ab-21/kernel-lifetime-review.md).

[vk-pipeline-cache-reuse-probe.c](vk-pipeline-cache-reuse-probe.c) grava/recarrega
um cache explícito com GS comum e NV passthrough. A recarga exige feedback de
hit e `FAIL_ON_PIPELINE_COMPILE_REQUIRED`; cache vazio deve exigir compilação.
Compara o desenho dos dois GS, cobertura e guards.
[Build](../scripts/build-cache-reuse-probe.py),
[r6/r7 e limites](../../docs/reports/audits/quasar-port-policy-r7-expanded-20261019/README.md).

[bc7-astc8-host.cpp](bc7-astc8-host.cpp) usa o mesmo encoder 8×8 da GPU, com
entrada RGBA ou blocos BC7 decodificados pela referência CPU Mesa. Os blocos
gerados são conferidos pelo decoder independente Arm.
[vk-bc7-astc8-allocation-probe.c](vk-bc7-astc8-allocation-probe.c) consulta os requisitos
BC7 UNORM/sRGB 4096² sem alocar memória nem submeter comandos GPU.
A sonda de padrões tem `subblocks` para cinco atualizações 4×4 em blocos
ASTC compartilhados e dumps opcionais da referência CPU.
[Evidência](../../docs/reports/bc7-astc8-20261019/README.md).
