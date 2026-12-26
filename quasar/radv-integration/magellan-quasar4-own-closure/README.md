# Quasar 4 — substituições auditadas

Perfil local `quasar4-own-closure`, pacote v0.3.0. A [auditoria dos 66 arquivos](../../../docs/reports/audits/jimvulkan-replacement-20261014/README.md) descreve substituições, trechos preservados e limites. Não representa 66 arquivos inteiros reescritos nem eliminação de toda coincidência textual.

Base Mesa `e1f3f372c4a661cd0e71a0cdafc4d469d56ecf35`, 35 patches, 156 entradas de fonte e 64 inputs externos fixados. A biblioteca foi reconstruída e conferida byte a byte com a testada no SM-S926B: 20 cenários raster, 26 BC, 15 controles e quatro pares ASTC. Jogos, CTS, scanout físico e ganho de desempenho não foram certificados.

Use `prepare-quasar4-own-closure.py SOURCE NOVO-RELATORIO.json` em um checkout limpo da base para aplicar a série; `--verify-only` confere um fonte já preparado. Mantenha o diretório Quasar junto ao fonte Mesa, pois os módulos próprios são inputs externos fixados.

```powershell
./quasar/scripts/build-quasar4-own-closure.ps1 `
  -SourceDirectory C:/work/mesa-own-closure `
  -OutputDirectory C:/work/build-own-closure `
  -GlslangDirectory C:/tools/glslang/bin `
  -PythonPackages C:/work/mesa-python-deps `
  -ApplyProfile
```

Para verificar o binário e as evidências locais, use `verify-owned-closure.py SOURCE BUILD DRIVER OUTPUT.json --llvm-bin NDK-LLVM-BIN`. Esse verificador exige os registros de GPU correspondentes. O `profile-tested.json` preserva o manifesto usado nos testes; a mudança posterior no perfil foi apenas o campo de validação, sem alterar fonte, patches, módulos ou build ID.

O [pacote local](../../../packages/quasar940-adrenotools/quasar4-owned-20261014/README.md) inclui driver, hashes e arquivo de fonte/evidências. Versões anteriores permanecem preservadas.
