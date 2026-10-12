# Estado vigente — 2026-10-11

Fonte ativo: [MAGELLAN 940](../quasar/radv-integration/magellan-940/README.md). Candidato: [reengine fix r9 MAGELLAN](../packages/quasar940-adrenotools/reengine-fix-r9-magellan/README.md). R8 ainda selecionada no telefone durante a revisão.

- Suporte específico a outras Xclipses/Titan retirado do perfil; mapa MGFX2 e estado inicial da 940 preservados. Identidades desconhecidas de SGPU são recusadas.
- Até três compilações ACO simultâneas em aparelhos com até 9 GiB físicos, quatro acima. Essa política não elimina compilação inédita nem substitui o cache.
- MemAvailable é compartilhado entre heaps, com reserva de 1 GiB na classe de 8 GB e 512 MiB acima. Tamanhos dos heaps preservados; budget é informação para o aplicativo, não limite rígido de RAM.
- Cache persistente mantido; novos controles de CPU/memória não invalidam shaders. Cache interno de pipelines já usa referências fracas.
- BC1–BC3 nativos; BC4 R8 exato; BC5 UNORM/BC7 2D ASTC 4×4; signed e BC6H em fallback. HDR não foi convertido para LDR.
- [GPUinfo 52457](https://vulkan.gpuinfo.org/displayreport.php?id=52457) publicado: consulta direta, headless, sem avaliação de surface/present ou CTS.

Build, replay e controles passam; escopo no [relatório](investigations/magellan-review-20261011.md). FPS/RAM e estabilidade na partida r9, teste físico no S24 de 8 GB, materiais molhados/plantas e sombras seguem pendentes. O aparelho usado nas sondas é SM-S926B de 12 GB; o teste do gate simulou a classe de 8 GB.

A assertion Wine `vkQueuePresentKHR` do amigo exige o status/log que a precede. A imagem sozinha não identifica OOM, device loss ou falha WSI; esse caso permanece aberto.
