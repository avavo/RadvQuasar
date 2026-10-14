# Quasar4 com correções P0–P3

Perfil combinado sobre Mesa `e1f3f372c4a661cd0e71a0cdafc4d469d56ecf35`.
O [perfil](profile.json) registra a ordem e os hashes dos cinco patches.
O consolidado, as quatro extensões e os patches de formatos permanecem
versionados separadamente. O perfil MAGELLAN ativo não foi alterado.

P0/P1 foi adaptado apenas para omitir a declaração duplicada de
`quasar-source-dir` em `meson.options`. Todos os hunks do driver são os mesmos
do candidato P0/P1. P2/P3 é aplicado sem alteração. A revisão de descoberta
ativa as quatro extensões por padrão somente no Xclipse 940. Variáveis e
propriedades explícitas continuam tendo precedência; não ativa sessões ADPF
solicitadas pela API sem negociação e chamadas da aplicação.

Para reproduzir, use um checkout limpo da base e aplique os patches na ordem
de `profile.json`, conferindo `git apply --check` e o código de saída de cada
etapa. A opção do Meson aponta para o diretório `quasar` deste projeto.
Compile com `quasar/scripts/build-radv-android.ps1`, sem aplicar outro overlay.
O build arm64 usa NDK r29/API 34, ACO, glslang 16.6.0 e bibliotecas de suporte
estáticas. O pacote AdrenoTools contém apenas `meta.json` e `vulkan.quasar.so`.

`prepare-quasar4-compat.py` avança somente um checkout isolado que já corresponda
ao perfil Quasar4 original. `--verify-only` confere o resultado combinado por
replay. O empacotador confere os fontes, ELF, comandos de dispatch, integridade
do ZIP e onze casos host da descoberta extraída do driver.

Os testes anteriores no celular pertencem aos componentes separados. Este
binário combinado tem compilação e verificações locais aprovadas; o reteste
no dispositivo, CTS e jogos está pendente. Não há medidas novas de FPS,
energia ou correção dos materiais do RE2.

RGB8 e P010 seguem os limites dos candidatos originais. A conversão PVRTC1
permanece uma ferramenta externa com licença própria, sem suporte PVRTC
anunciado no driver ou integração automática nos jogos.
