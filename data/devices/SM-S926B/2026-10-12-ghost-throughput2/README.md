# Ghost: abertura com Quasar 4 Throughput 2

Driver carregado confirmado em /proc/22121/maps:
files/contents/adrenotools/Quasar 4 Throughput 2/vulkan.quasar.so.
Hash do binário entregue: b682e34bb7a306912288039c5d477d42f6f3fcb9b9e0351d96c8bba5273cd721.

Coleta somente de leitura, sem sondas concorrentes ou alteração de gráficos.
As variáveis do compilador não sobrescrevem os defaults do novo pacote.
VKD3D_DEBUG=trace, DXVK_LOG_LEVEL=debug e WINEDEBUG=+warn,+err,+fixme
permaneceram como configurados pelo usuário para os logs.

Primeiras telas: 0,4 FPS no fundo preto de inicialização e 30,6 FPS no logo.
São dados de carregamento, não benchmark de gameplay. O log do primeiro
minuto informa 41,5 FPS agregado, também sem cena comparável ao pai.
Threads PsoCreateLow ocuparam quase toda a CPU durante a criação de pipelines.

Os sete pontos da primeira janela de cerca de 30 segundos mantiveram os
seis contadores gpu_info em zero. GPU busy/clock variaram; memória PSI full
avg10 inicial estava em 0,13%. Não houve medição pareada de ganho adicional
no Ghost, teste longo de estabilidade ou declaração de correção das texturas.

O log também informa ADPF indisponível neste processo: dlopen(libandroid.so)
falhou por símbolo OpenSSL_add_all_algorithms exigido por libsqlite.so.
Isso limita o backend de hints automático desta sessão; não foi alterado
para não misturar mudanças com a observação do driver.

Atualização: após a compilação, o jogo entrou em uma cena renderizada.
A captura after-shader-screen.png mostra 28,1 FPS. Não é a mesma cena do
registro anterior de gameplay com Throughput1; portanto não quantifica
ganho adicional. Os contadores de falhas GPU continuaram em zero.
