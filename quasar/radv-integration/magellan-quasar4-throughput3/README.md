# Quasar 4 Throughput 3 — carregamento do backend ADPF

Pai: `magellan-quasar4-throughput2`, mantendo as quatro extensões privadas,
correções RGB8/P010 e as políticas de GPU/compilador já testadas.

Mudança somente em `vk_xclipse_adpf.c`, `vk_quasar_android.c` e no helper
`vk_android_performance_loader.h`. O caminho normal usa a biblioteca NDK
libandroid.so. Se o linker informar exatamente a falha sqlite/
OpenSSL_add_all_algorithms observada no Wine/Bionic, o helper tenta carregar
a dependência de criptografia do Android por caminho absoluto e RTLD_LOCAL,
e repete o carregamento da biblioteca pública. Não modifica o ambiente,
não injeta RTLD_GLOBAL e não substitui uma biblioteca já carregada com
o mesmo nome. Bibliotecas de criptografia do sistema e OpenSSL 3 podem
conviver porque têm SONAMEs diferentes, conforme a sonda deste dispositivo.

O fallback é compatibilidade específica desse ambiente Android, não uma
API pública de criptografia garantida pelo NDK. Em outros layouts/símbolos
ou namespaces restritos, o backend permanece indisponível. Não usar APIs
privadas de DVFS, escrever em sysfs ou contornar políticas térmicas.
NODELETE mantém código de destrutores TLS Android/Binder mapeado após
fechar sessões; as referências dos handles continuam sendo liberadas.

O ADPF automático mantém a seleção limitada a oito threads do próprio
processo e o target de 30 FPS usado pelo pai. Seu intervalo entre marcadores
é uma heurística de frame, não medição separada de tempo CPU/GPU. Não foi
adicionado dado inventado de GPU nem garantido aumento de clock/FPS.
Sessões explícitas das extensões QUASAR seguem os pedidos da aplicação.

Os 136 inputs Mesa fora dos três arquivos runtime são byte a byte iguais
ao pai. O cache usa o build ID de codegen do pai
`82f8f218bd4bb5fff31c9b4a250ab0f9fd8ef72a` via a opção Mesa radv-build-id.
Essa compatibilidade só é válida porque não mudou código GPU/compilador.
O preparo/verificador rejeita mudanças fora do escopo. Uma futura mudança
de shaders deve abandonar esse override e gerar sua própria identidade.

No SM-S926B, os UUIDs de cache do pai e candidato são iguais:
`212e9ff8605d1c20a9249e693b81872e`. A sessão ADPF real foi criada,
reportActualWorkDuration retornou zero e a finalização passou. Sete cenários
do loader e o teste concorrente de lifecycle também passaram. A ponte
Vulkan instalada executou quatro submits vazios e finalizou corretamente;
esse teste usou o preload de crypto necessário para iniciar aquele loader
na sonda. Não é comprovação do ganho de FPS dentro do Ghost sem preload.

Não foram repetidas sondas de renderização neste delta runtime. Validação
de GPU do pai continua componente herdado; perdas de fidelidade BC5/BC7
da conversão ASTC continuam. Sem CTS nem promessa de correção de materiais.
