# Quasar 4 Throughput 3 — backend ADPF

Importe Quasar-v0.2.6-quasar4-throughput3-AdrenoTools.zip e selecione
**Quasar 4 Throughput 3** no Winlator. ZIP AdrenoTools puro: meta.json e
vulkan.quasar.so na raiz. A instalação não exige novo Wrapper ou PC.

Corrige a falha de carregamento libandroid.so/sqlite/OpenSSL observada no
processo Wine/Bionic. Usa a dependência de criptografia do Android com
RTLD_LOCAL só nessa falha específica, mantendo OpenSSL 3 separado. Não
injeta símbolos globais ou substitui uma biblioteca já carregada. Se o
layout/namespace/símbolos não permitirem, os hints ficam indisponíveis.
Esse fallback depende do ambiente Android e não é garantia do NDK.

Uma sessão ADPF real foi aceita no SM-S926B; reportActualWorkDuration
retornou zero. Testes de falha, concorrência e finalização passaram. A
sonda pelo Wrapper executou submits vazios e finalizou corretamente,
usando o preload de sistema necessário para iniciar aquele loader.
**O funcionamento dentro do Ghost sem preload e o ganho de FPS precisam
ser conferidos na próxima abertura.** ADPF continua sendo uma solicitação
ao sistema, sem forçar clocks ou ignorar limites térmicos/bateria.

Mantém os shaders, layouts e políticas GPU da Throughput2. O UUID do cache
foi verificado igual ao pai para reaproveitar shaders compatíveis; os
caches anteriores permanecem. Não promete eliminar qualquer compilação
que o jogo precise fazer. O ADPF automático mantém o target anterior de
30 FPS e usa intervalos inferidos, sem inventar tempo de trabalho da GPU.

Preserva as quatro extensões privadas ABI v1 e as correções limitadas de
RGB8/P010/filtragem. RGB8 usa RGBA8 internamente, nos usos validados; P010
fica nos layouts Samsung com acesso CPU reconhecidos e nearest. Sem
validação nova de decoder/câmera real. PVRTC continua conversão externa.

Sondas de renderização pertencem ao componente pai; não foram repetidas
com este delta runtime. Perdas de fidelidade BC5/BC7 da conversão ASTC
continuam; este pacote não declara correção das texturas ausentes do Ghost
ou materiais do RE2. Sem CTS ou ganho de FPS quantificado.

Quasar4-throughput3-source.zip contém patches, perfis, SDK, fontes Quasar,
scripts, testes e licenças. artifact.json associa validação e hashes.
Base Mesa e1f3f372c4a661cd0e71a0cdafc4d469d56ecf35. O override de cache
só é válido para este delta runtime com codegen igual ao pai; alterações
futuras de GPU/compilador precisam de uma identidade nova.
