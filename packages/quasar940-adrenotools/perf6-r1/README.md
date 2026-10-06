# perf6-r1 — perf6 revisado, experimental

**Candidato posterior:** [perf6-r2](../perf6-r2/README.md) inclui identificação
Xclipse 940 para a camada BCn baseada em nome encontrada no Winlator vanilla.
O r1 continua com o nome antigo e não inclui essa compatibilidade; não
tratar o teste ADPF abaixo como fix visual do Cuphead.

`AMD_RADV_Quasar_v0.2.5_perf6-r1.zip` = [perf6](../perf6/README.md) (0001–0037)
+ [0038](../../../quasar/radv-integration/mesa-26.3-devel/adpf-lifecycle-20261006/README.md).
O perf6 original fica preservado como histórico: não substituir seus hashes ou resultados.

Corrige o lifecycle do ADPF: inicialização/timestamps serializados, thread auxiliar
encerrada e aguardada no último `vkDestroyDevice`, sessão liberada e biblioteca fechada.
Somente dispositivos Xclipse 940 ativam o hook. O helper para ao perder o serviço.
Dispositivos simultâneos compartilham a sessão por refcount; recriação reinicializa o estado.

Mantém modo de espera **1**, CBFLUSH **all**, `s_delay_alu` desligado e ASTC **opt-in desligado**.
Não altera shaders, BCn, prefetch, PWS, heap ou limite MEMGUARD. Não usar knobs experimentais
para a primeira comparação; não confundir o teste de lifecycle com um benchmark de FPS.

**Validação:** replay 38 patches/114 arquivos, build Android e 25 testes focados PASS.
No S926B, o C real do ADPF passou 16 ciclos × 8 presenters × 100 chamadas,
rescan e cinco caminhos de falha; mais 55 checks host fundamentais PASS.
Serviço ADPF simulado; sem Vulkan/submit/GPU.
**Serviço real, regressão GPU e jogos/FPS: NOT TESTED nesta revisão.**

[Manifest e resultados](../../../data/devices/SM-S926B/2026-10-06-perf6-audit-34/RESULTS.md).
ZIP fica em Downloads do PC. A existência do arquivo não prova seleção no launcher.
