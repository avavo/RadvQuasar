# Build Quasar — Android arm64

A build atual usa a árvore [`mesa/`](../mesa/) incluída neste repositório, no commit-base `3c51dc0c`. Executar `python quasar/scripts/mesa-source.py` e `quasar/scripts/build-vendored-mesa.ps1` a partir da raiz. O perfil padrão é o decoder exato próprio da v0.4.1, ABI v9. [Comandos, dependências e identidade completa](radv-integration/vendored-mesa-own-bptc-20261015/README.md). Esse caminho não aplica uma série de patches sobre fonte temporária externa. As instruções e perfis abaixo reproduzem versões históricas.

O perfil atual [Quasar 4 — revisão dos resíduos](radv-integration/magellan-quasar4-own-residual/README.md) usa `prepare-quasar4-own-residual.py`, `build-quasar4-own-residual.ps1` e `verify-owned-residual.py`: 36 patches e 65 inputs externos. A revisão corrige a separação entre ABI/dados e código executável de compatibilidade. Os perfis abaixo permanecem como histórico, com seus inputs externos arquivados nos respectivos pacotes de fonte/evidências.

O perfil histórico [Quasar 4 — substituições auditadas](radv-integration/magellan-quasar4-own-closure/README.md) usa `prepare-quasar4-own-closure.py` e `build-quasar4-own-closure.ps1`: 35 patches e 64 inputs externos. `verify-owned-closure.py` confere fonte, binário e evidência nativa. A revisão dos 66 arquivos inclui decisões explícitas de preservação de upstream/ABI/hardware; não implica 66 arquivos inteiros reescritos. O diretório Quasar acompanha o checkout Mesa na reprodução.

O perfil [Quasar 4 — diagnósticos próprios](radv-integration/magellan-quasar4-own-diag/README.md) usa `prepare-quasar4-own-diag.py` e `build-quasar4-own-diag.ps1`. Substitui seis módulos antigos por `src/quasar_diagnostics.c` e `include/quasar_diagnostics.h`, com 25 patches e 41 inputs externos fixados. Build, host e controles nativos passaram para o hash registrado. `test-quasar-diagnostics.py` exercita a implementação real; `package-quasar4-own-diag.py` exige evidência do aparelho. O diretório Quasar precisa acompanhar o fonte Mesa na reprodução.

O [Quasar 4 Minimal](radv-integration/magellan-quasar4-minimal/README.md) reproduz a limpeza de código com `prepare-quasar4-minimal.py` e `build-quasar4-minimal.ps1`. Build, replay, testes host e controles nativos no SM-S926B passaram para o hash registrado; jogos e CTS não foram testados. É uma série própria de 24 patches, com ABI de cache distinta. O pacote com GPU validada é gerado por `package-quasar4-minimal.py --device-evidence DIRETORIO`, que exige os registros e readbacks correspondentes. Os comandos abaixo continuam reproduzindo as entregas anteriores.

Para a entrega de paridade de 14/10, usar [Quasar 4 Paridade](radv-integration/magellan-quasar4-parity/README.md):
`build-quasar4-parity.ps1`, `prepare-quasar4-parity.py` e
`verify-mesa-series.py --profile quasar4-parity`. Esse perfil inclui as extensões,
memória protegida Samsung e quatro filas; a ABI de cache foi atualizada.

[Perfil MAGELLAN isolado](radv-integration/magellan-940/README.md): base oficial Mesa `e1f3f372c4a661cd0e71a0cdafc4d469d56ecf35`, 26.3.0-devel, com o patch consolidado, os deltas P0/P1 e P2/P3 e a classificação da Xclipse 940 como GPU integrada. Não aplicar a série histórica em conjunto. A opção Meson `quasar-source-dir` está incluída no delta P0/P1 e na cobertura do replay.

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

Para as sondas de formatos, incluindo coletor e seis shaders SPIR-V 1.6:

```powershell
./quasar/scripts/build-format-p01-probes.ps1 `
  -MesaSource C:/work/mesa-src `
  -Output C:/work/format-p01-probes
```

O diretório novo recebe os probes, `collector`, `run.sh` e `build.json` com hashes. Probes compilados com warnings como erros; testes de GPU exigem execução Android separada. [Procedimento e resultados P0/P1](../docs/investigations/format-p01-20261012.md).

Para aplicar somente o fonte arquivado r9 num checkout limpo, usar `apply-magellan-profile.py SOURCE OUTPUT --manifest quasar/radv-integration/magellan-940/profile-r9.json`. Isso não reproduz automaticamente o ambiente de build antigo.

Sondas P2/P3 e conversor PVRTC1 por software:

```powershell
./quasar/scripts/build-format-p23-probes.ps1 `
  -MesaSource C:/work/mesa-src `
  -Output C:/work/format-p23-probes
```

Saídas arm64 Android API 34: `video-probe`, `pvrtc-decode`, dois shaders, runner e hashes. O decoder oficial Imagination é distribuído sob MIT, com licença/proveniência em `third_party/powervr-pvrtc`. [Procedimento e escopo P2/P3](../docs/investigations/format-p23-20261012.md). Para reproduzir o fonte P0/P1 anterior, usar `--manifest quasar/radv-integration/magellan-940/profile-format-p01.json` num checkout limpo.
