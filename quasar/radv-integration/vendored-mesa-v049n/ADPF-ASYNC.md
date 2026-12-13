# ADPF fora do caminho de apresentação — Quasar v0.4.9N

## Mudanças

`vk_xclipse_adpf_frame()` antes chamava `APerformanceHint_reportActualWorkDuration()` sincronicamente e mantinha `adpf_mtx` durante a chamada. O mesmo mutex protege o limite de apresentação; uma ida lenta ao serviço Android podia segurar a thread que entrega trabalho à GPU.

Na 0.4.9N, a thread de apresentação só calcula o intervalo entre frames, o coloca numa fila limitada a 16 entradas e sinaliza a worker existente. A worker chama `reportActualWorkDuration()` fora do mutex. Se o serviço ficar para trás e a fila encher, descarta o registro mais antigo para manter medições recentes. A worker também chama `APerformanceHint_setThreads()` fora do mutex.

Se não for possível criar a worker, o caminho síncrono anterior continua como fallback para manter o ADPF funcional.

A sessão inicial passa a conter apenas a thread de apresentação. A busca de threads ocupadas em `/proc/self/task` roda imediatamente na worker; as chamadas seguintes continuam espaçadas em um segundo. Assim a leitura de até 512 arquivos `stat` sai da primeira apresentação.

Um contador protege a vida da sessão enquanto as chamadas externas rodam sem o mutex. `vk_xclipse_adpf_disable_inferred()` espera essas chamadas terminarem antes de fechar a sessão; a destruição do dispositivo também aguarda a worker.

## Validação e limite

O driver ARM64 Android foi recompilado com ThinLTO. A compilação confirma os caminhos C e a integração do cabeçalho da fila. A política de fila é limitada e descarta primeiro amostras antigas; falha `EPIPE` encerra o worker como antes. A abertura do serviço e a criação da primeira sessão ADPF continuam síncronas na primeira apresentação.

Não há comparação de latência/FPS nem teste de jogo nesta build porque nenhum aparelho ADB estava conectado. A mudança reduz trabalho síncrono no caminho de apresentação por construção, mas o ganho no aparelho ainda precisa ser medido. O shader compiler, os binários de shader e os formatos não mudaram; o identificador de cache de pipelines permanece igual.
