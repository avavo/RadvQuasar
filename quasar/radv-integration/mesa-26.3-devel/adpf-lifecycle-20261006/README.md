# 0038 — lifecycle e concorrência do ADPF

Aplicar depois de 0001–0037. Pacote [perf6-r1](../../../../packages/quasar940-adrenotools/perf6-r1/README.md).
Criado após a revisão do perf6 e autorização do usuário para resolver os achados.

## Causa e correção

| Achado no 0033/perf6 | Evidência de código | Correção 0038 |
| --- | --- | --- |
| Helper detached com loop infinito; sem fechamento da sessão/biblioteca | `adpf_rescan_main`, `PTHREAD_CREATE_DETACHED`; nenhum `closeSession`/join no destroy | Worker joinable, wake por condvar, join antes de closeSession/dlclose, refcount por device |
| Estado ON publicado antes do timestamp e escrita fora do mutex | `adpf_init` publica ON; caller escreve `adpf_last_frame_ns` depois, enquanto outro presenter pode usá-lo | Inicialização e todos os timestamps sob o mesmo mutex; relógio lido dentro do lock |
| Hook no runtime comum sem filtro de modelo | `vk_common_QueueSubmit2` chamava ADPF em qualquer submit vazio com fence | Flag inicialmente zero em `vk_device_init` (memset), marcada somente em CreateDevice do 940 |
| Falha do serviço após inicialização ignorada | retorno de report/setThreads não desativava o recurso | EPIPE desliga hints e acorda/encerra helper; limpeza no último DestroyDevice |

Defeitos estáticos **SUPPORTED** pelo código anterior; não são causa comprovada de
nenhum crash/hang/FPS anterior do RDR2. A correção é **IMPLEMENTED** e validada no teste
de lifecycle do C real com API ADPF simulada no S926B. Não extrapolar para o serviço real.

Arquivos Mesa alterados: `radv_device.c`, `radv_android.c`, `vk_device.h`,
`vk_queue.c`, `vk_xclipse_adpf.c`, `vk_xclipse_adpf.h`. Não muda shaders/PM4,
geometria, BCn, waits, orçamento de memória ou presets do launcher.

## Reprodução e limites

`verify-mesa-series.py <mesa> <output.json> --through 38` agora verifica a série inteira.
O export mecânico de delta inclui a versão base dos `--extra-path` existentes;
antes, um arquivo existente fora dos patches anteriores podia sair incorretamente
como arquivo novo. Default do verificador continua 0001–0022.

`build-adpf-lifecycle-test.ps1 -MesaSource <mesa> -Output <new-dir>` compila
`adpf_lifecycle_device.c` com NDK/API34 e `-Werror`. Rodar o executável via ADB,
`timeout 30`; ele não carrega o driver nem submete GPU, e usa mock de libandroid.
Não chama APIs reais de hint nem muda launcher/clocks/propriedades.

**PASS:** 38/114 replay, build Android, 25 contratos host, 12.800 chamadas
concorrentes em 16 ciclos, rescan, hints desligados e cinco falhas simuladas;
mais 55 contratos host fundamentais preservados.
**OPEN / NOT TESTED:** ganho de FPS, serviço ADPF real, identificação exata de
present no hook de submit vazio, regressão GPU/jogos do perf6-r1. Um submit vazio
com fence é heurística, não prova universal de um quadro apresentado.

[Resultados e manifest](../../../../data/devices/SM-S926B/2026-10-06-perf6-audit-34/RESULTS.md).
