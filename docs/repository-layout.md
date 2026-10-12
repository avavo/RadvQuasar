# Estrutura do repositório

## Fonte ativo

`quasar/radv-integration/magellan-940/`: `profile.json`, `quasar-magellan.patch` sobre Mesa oficial e helpers próprios de concorrência/orçamento. Não aplicar também os patches históricos.

`apply-magellan-profile.py` aplica/verifica; `build-magellan.ps1` é a entrada de build. `build-radv-android.ps1` contém a configuração NDK/Meson comum; `build-jim-radv-reference.ps1` é wrapper de compatibilidade.

## Ferramentas e entregas

`quasar/tools/` contém sondas Android; `quasar/tests/` contém testes host/shaders. `docs/investigations/` reúne conclusões; `data/devices/` reúne rodadas revisadas. `packages/quasar940-adrenotools/` contém metadata. ZIPs em `dist/`/Downloads ficam fora do Git.

## Histórico

`quasar/radv-integration/mesa-26.3-devel/` preserva a evolução 0001–0057 para bisseção. `archive/` e resultados datados conservam o bring-up, inclusive outros chips; não integram o suporte compilado ativo.

Caminhos de fixtures preservados para manter reprodutores. README/status/build apontam para o perfil consolidado. Política de publicação: [CONTRIBUTING](../CONTRIBUTING.md).
