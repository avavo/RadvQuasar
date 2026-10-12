# Quasar — Xclipse 940 / MAGELLAN

Driver Vulkan experimental para Samsung Xclipse 940 / Exynos 2400, desenvolvido com evidência no hardware. Graphics usa RADV + ACO; o backend próprio de compute é restrito e opt-in.

## Estado em 2026-10-11

O fonte ativo é o [perfil MAGELLAN](quasar/radv-integration/magellan-940/README.md): um patch consolidado sobre Mesa 26.3.0-devel, sem suporte específico às outras Xclipses. O mapa compartilhado necessário à 940 e as licenças foram preservados.

A [r9 MAGELLAN](packages/quasar940-adrenotools/reengine-fix-r9-magellan/README.md) acrescenta limite de compilações ACO por classe de RAM, orçamento físico compartilhado entre heaps e profiling CPU desligado por padrão. Build e sondas passaram; ganho de FPS e redução de RAM na partida ainda precisam ser medidos. A r8 permanece selecionada no telefone durante a revisão.

O Quasar está no [Vulkan GPUinfo, relatório 52457](https://vulkan.gpuinfo.org/displayreport.php?id=52457): Vulkan 1.4.363 e 250 extensões consultadas diretamente no ICD. Não representa certificação CTS.

Os defeitos de roupa molhada, cabelo, plantas e sombras do RE2 permanecem abertos. Os readbacks BC6H HDR, BC7 e BC4 passaram nos controles; a r8 também apresentou o defeito com BC7 sem ASTC. Não há causa única comprovada.

| Área | Entrada |
| --- | --- |
| Estado e pendências | [docs/current-status.md](docs/current-status.md) |
| Fonte ativo e defaults | [MAGELLAN](quasar/radv-integration/magellan-940/README.md) |
| Build Android | [quasar/BUILDING.md](quasar/BUILDING.md) |
| Validação desta revisão | [ACO / memória / BCn](docs/investigations/magellan-review-20261011.md) |
| Entregas | [packages/](packages/README.md) |
| Estrutura | [repository-layout](docs/repository-layout.md) |

A série antiga e os resultados datados continuam disponíveis para reprodução e bisseção. Texturas extraídas de jogos, decompilações proprietárias e dumps privados ficam fora das publicações. Veja [CONTRIBUTING](CONTRIBUTING.md).
