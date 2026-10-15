# Estrutura do repositório

Atualização de 14/10: v0.3.1 entregue ao celular, perfil em `quasar/radv-integration/magellan-quasar4-own-residual/`, metadados em `packages/quasar940-adrenotools/quasar4-owned-residual-20261014/`. Derivadas públicas ficam em `reports/audits/*/public/`, `data/devices/*/*/public/` e `packages/*/*/public/`. Builds, snapshots auxiliares, logs brutos e capturas privadas ficam locais e ignorados. [Registro da entrega](history/quasar-v031-delivery-20261014.md).

## Fonte ativo

`quasar/radv-integration/magellan-quasar4-own-residual/`: `profile.json` fixa 36 patches, 156 entradas de fonte e 65 inputs Quasar sobre Mesa oficial. Os perfis anteriores permanecem históricos. O plano da próxima sessão é manter a fonte Mesa diretamente no repositório e atualizar a base; essa migração ainda não foi executada.

`prepare-quasar4-own-residual.py` aplica/verifica; `build-quasar4-own-residual.ps1` é a entrada de build. `build-radv-android.ps1` contém a configuração NDK/Meson comum; `verify-owned-residual.py` confere o binário e os registros brutos locais. Derivadas públicas mantêm os hashes dos originais e não substituem esses registros na verificação local.

## Ferramentas e entregas

`quasar/tools/` contém sondas Android; `quasar/tests/` contém testes host/shaders. `docs/investigations/` reúne conclusões; `data/devices/` reúne rodadas revisadas. `packages/quasar940-adrenotools/` contém metadata. ZIPs em `dist/`/Downloads ficam fora do Git.

## Histórico

`quasar/radv-integration/mesa-26.3-devel/` preserva a evolução 0001–0057 para bisseção. `archive/` e resultados datados conservam o bring-up, inclusive outros chips; não integram o suporte compilado ativo.

Caminhos de fixtures preservados para manter reprodutores. README/status/build apontam para o perfil consolidado. Política de publicação: [CONTRIBUTING](../CONTRIBUTING.md).
