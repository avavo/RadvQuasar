# MAGELLAN + quatro extensões QUASAR privadas

Candidato separado, não promovido ao perfil ativo.
[SDK/contrato](../../extensions/README.md),
[pacote](../../../packages/quasar940-adrenotools/quasar4-experimental/README.md),
[validação](../../../data/devices/SM-S926B/2026-10-12-quasar4/README.md).

Base Mesa: `e1f3f372c4a661cd0e71a0cdafc4d469d56ecf35`, versão 26.3.0-devel.
A série é explicitamente o consolidado
[`quasar-magellan.patch`](../magellan-940/quasar-magellan.patch), SHA-256
`12f761276eaba809814ff50bb22a379228d186caa3302e2ed56df8cd9a792be5`,
seguido de [`0001-quasar-four-private-extensions.patch`](0001-quasar-four-private-extensions.patch).
Não incorpora automaticamente patches posteriores do MAGELLAN, incluindo
o candidato independente format-p01. [Perfil replay PASS](profile.json).

Para reproduzir o fonte já testado, crie um checkout/worktree separado na
base indicada e aplique os dois patches na ordem acima. Não aplique sobre
uma árvore que já contenha esses patches ou outros candidatos.

```powershell
$BaselinePatch = (Resolve-Path quasar/radv-integration/magellan-940/quasar-magellan.patch).Path
$QuasarPatch = (Resolve-Path quasar/radv-integration/magellan-quasar-hints/0001-quasar-four-private-extensions.patch).Path
git -C $MesaSource apply --check $BaselinePatch
git -C $MesaSource apply $BaselinePatch
git -C $MesaSource apply --check $QuasarPatch
git -C $MesaSource apply $QuasarPatch
python quasar/scripts/verify-quasar-hints.py $MesaSource $ReplayOutput
```

Execute da raiz do projeto e confira o código de saída de cada comando antes
de prosseguir. Para desenvolver uma
versão nova a partir do consolidado, use
`python quasar/scripts/prepare-quasar-hints.py $MesaSource` em uma árvore
isolada. O preparador gera SDK/registry, integra o runtime e emite o delta;
ele adiciona o baseline ao index **desse checkout separado** para calcular
o delta. Não execute sobre um checkout de trabalho compartilhado.
`--refresh-runtime` atualiza uma árvore preparada sem duplicar a integração.

Build com o script Android existente, sem `-ApplyQuasarOverlay`:

```powershell
./quasar/scripts/build-radv-android.ps1 `
  -SourceDirectory $MesaSource -OutputDirectory $BuildDirectory `
  -QuasarSourceDirectory (Resolve-Path quasar) `
  -GlslangDirectory $GlslangDirectory -Ndk $AndroidNdk `
  -Python $Python -PythonPackages $PythonPackages -Ninja $Ninja -Jobs 4
```

O build usado neste pacote é arm64, Android API 34, NDK r29, ACO,
glslang 16.6.0. O delta também declara `quasar-source-dir` em `meson.options`,
opção requerida pelo baseline que não a incluía.

Compile o teste host de `../../tests/test_quasar_policy.c` com
`vk_quasar_policy.c`, C11 e os includes do SDK Vulkan preparado.
Compile `../../tools/vk-quasar-hints-probe.c` com NDK arm64/API 34, includes
da mesma árvore Mesa e `-ldl`. O runner Android
`../../scripts/run-quasar-hints-device.sh` exige driver/probe no mesmo
diretório e um nome novo de diretório de resultados.

O empacotador `../../scripts/package-quasar-hints.py` verifica que driver e
probe correspondem aos hashes dos testes, que todos os modos passaram e
que os contadores ficaram estáveis. Não publica, instala ou seleciona o driver.
