# Build MAGELLAN 940 — Android arm64

[Perfil ativo](radv-integration/magellan-940/README.md): base oficial Mesa `e1f3f372c4a661cd0e71a0cdafc4d469d56ecf35`, 26.3.0-devel, com um patch consolidado. Não aplicar a série histórica em conjunto.

Requisitos: Git, Python com Meson/Mako/PyYAML, Ninja, NDK r29 e glslang 16.6.0. Usar checkout limpo no commit base e output novos.

```powershell
# A partir da raiz do Quasar.
./quasar/scripts/build-magellan.ps1 `
  -SourceDirectory C:/work/mesa-src `
  -OutputDirectory C:/work/build-magellan `
  -GlslangDirectory C:/tools/glslang-16.6.0/bin `
  -PythonPackages C:/tools/python-packages `
  -ApplyProfile
```

Com perfil já aplicado, omitir `-ApplyProfile`: o verificador confere o fonte antes da compilação. Saídas: `vulkan.quasar.so`, `source-replay.json`, logs/manifests. `-Jobs` controla a build no PC, padrão quatro, independente do gate ACO em runtime.

```powershell
python quasar/scripts/verify-mesa-series.py C:/work/mesa-src C:/work/replay.json --profile magellan
```

Replay compara bytes LF dos inputs alterados. No Windows, o helper materializa o stub sync Android somente quando contém o link upstream exato; o verificador aceita apenas os bytes do destino oficial. Essa adaptação não integra o patch do driver.

Build PASS não equivale a validação GPU/partida. ZIP: `meta.json` e `vulkan.quasar.so` na raiz, com hash testado registrado. Builder antigo é wrapper de compatibilidade. `--profile reengine-r8` reproduz a série anterior.
