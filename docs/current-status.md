# Quasar — estado atual

Atualizado em 2026-09-19. Este é o índice vigente; documentos com data no nome
são snapshots históricos.

## Estado comprovado

**PROVADO NO S926B:** UAPI SGPU, BO/mmap/VA/BO-list, IB/CS, WAIT_CS/fence,
readback, relocations, pipeline persistente, rebind de programa e rebind do BO
de dados/descritor. O caminho restrito Mesa 24 SPIR-V → NIR → Quasar XIR →
emitter → SGPU executa compute real no SM-S926B.

O marco mais novo acrescenta uma API que recebe `nir_shader` pertencente ao
chamador. Ela foi desenhada para o ponto em que RADV já possui NIR canônico e
foi exercitada no aparelho até a GPU. Isso ainda não é uma integração RADV:
o cliente abre o backend Quasar diretamente.

O fork Jim/Mesa 26.2.1 também compila integralmente para Android/aarch64 com
NDK r29: 839/839 ações e um ICD ELF AArch64 válido. Esse resultado é
**PROVADO SOMENTE NO HOST**; o `.so` não foi carregado no S926B porque ainda
contém perfis 920/530 sem validação para o chip rev 940.

Um segundo build aplicou o overlay Quasar no ponto de NIR canônico do
`radv_compile_cs`, ligou lowering/XIR/emitter no próprio ICD e passou 843/843.
O hook é shadow, desligado por padrão e ainda não executado; não instala o
programa Quasar. Classificação: **PROVADO SOMENTE NO HOST**.

A função menor usada pelo hook, `sgpu_nir_compile_program()`, foi executada no
cliente Quasar no S926B: seus 65.536 bytes foram comparados com o pipeline e os
mesmos bytes completaram três CS/WAIT. A função é **PROVADO NO S926B**; isso
não promove o overlay RADV, que continua sem runtime.

- [Ponte NIR para RADV e auditoria 920](../data/devices/SM-S926B/2026-09-19-radv-integration-01/RESULTS.md)
- [Build do hook shadow RADV→Quasar](../data/devices/SM-S926B/2026-09-19-radv-shadow-build-01/RESULTS.md)
- [Ponte de programa executada no S926B](../data/devices/SM-S926B/2026-09-19-radv-shadow-bridge-gpu-01/RESULTS.md)
- [Execução bruta do binário final](../data/devices/SM-S926B/2026-09-19-radv-nir-seam-gpu-02/run.log)
- [Rebind de recurso anterior](../data/devices/SM-S926B/2026-09-19-nir-resource-rebind-gpu-01/RESULTS.md)
- [Auditoria de referências externas](../data/devices/SM-S926B/2026-09-19-external-audit-01/RESULTS.md)

## Limite atual

- Um SSBO: set 0, binding 0, 64 KiB.
- Compute 1×1×1 e formas escalares explicitamente aceitas pelo lowering.
- Programa e descritor construídos pelo Quasar a partir de perfis comprovados.
- Fences reais por seqno/WAIT_CS; sem alegação de timeline Vulkan.
- Graphics, imagens, WSI, apresentação e driver Vulkan completo: não suportados.

Não há evidência versionada no checkout para dois bindings, múltiplas lanes,
address arithmetic por VGPR ou os arquivos `sgpu_isa.c`/`xclipse-isa.xml`
citados num prompt externo. Esses itens permanecem **NÃO PROVADO**.

## Integração RADV

O fork `JimVulkan/radv-xclipse` é referência de arquitetura para o Xclipse 920.
Ele mostra os pontos corretos em physical device, winsys, queue, command buffer,
pipeline compute, NIR/ACO e descriptors, mas seu detector não conhece o chip
rev `0x02600200` do 940 e seus mapas Titan/A55 não pertencem ao S926B.

Estado honesto:

- Quasar compute restrito: funcional dentro do subconjunto comprovado.
- Fronteira RADV→NIR→Quasar: API pronta e GPU-validada com NIR Mesa.
- Objetos RADV/Vulkan reais chamando essa fronteira: ausentes.
- Baseline RADV Android: build completo, sem execução (**PROVADO SOMENTE NO HOST**).
- Hook RADV→Quasar: compila e liga, sem chamada runtime (**PROVADO SOMENTE NO HOST**).
- Integração RADV estimada: 12% (**INFERÊNCIA**).
- Vulkan Compute end-to-end via RADV: 0% (**NÃO PROVADO**).

## Próximo critério de saída

Criar o adapter buildável entre `radv_pipeline_compute.c`, a API de NIR
emprestado e o backend Quasar, incluindo a ponte mínima de BO/VA/submit/sync no
`radv_winsys`. Só então carregar um perfil 940 explícito e encaminhar um
dispatch real de uma aplicação Vulkan. O primeiro teste permanece no contrato
set0/binding0/+1; dois bindings só entram após prova separada no S926B.
