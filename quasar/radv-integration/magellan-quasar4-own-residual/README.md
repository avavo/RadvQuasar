# Quasar 4 — segunda revisão dos resíduos

Perfil `quasar4-own-residual`, versão local v0.3.1. [Revisão e limites](../../../docs/reports/audits/jimvulkan-residual-review-20261014/README.md).

36 patches, 156 entradas de fonte e 65 inputs externos fixados sobre Mesa `e1f3f372c4a661cd0e71a0cdafc4d469d56ecf35`. As políticas de encoding, NSA, coerência, MSAA/FMASK, tipos UMA e formatos foram reimplementadas; ainda existem 206 linhas coincidentes, incluindo código executável de integração/compatibilidade. Não se afirma “zero JimVulkan”.

Use `prepare-quasar4-own-residual.py SOURCE NOVO-RELATORIO.json` em um checkout limpo da base para aplicar a série, ou acrescente `--verify-only` em um fonte preparado. O diretório Quasar acompanha o checkout Mesa como input externo fixado. `build-quasar4-own-residual.ps1` tem os mesmos parâmetros documentados em [BUILDING](../../BUILDING.md). `verify-owned-residual.py SOURCE BUILD DRIVER OUTPUT.json --llvm-bin NDK-LLVM-BIN` confere fonte, binário e evidências locais.

A biblioteca testada passou em 20 cenários raster, 26 BC, 15 controles nativos, nove pares MSAA e quatro pares ASTC. Dois modos MSAA 8× ficaram SKIP em ambas as builds. Jogos, CTS, scanout físico e ganho de desempenho não foram certificados.

[Pacote local v0.3.1](../../../packages/quasar940-adrenotools/quasar4-owned-residual-20261014/README.md). O perfil e o pacote v0.3.0 permanecem como histórico, com os fontes externos correspondentes no arquivo de evidências daquela versão.
