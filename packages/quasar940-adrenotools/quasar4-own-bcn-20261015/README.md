# Quasar v0.4.1 — BCn exato próprio

Build experimental para Xclipse 940 sobre Mesa `3c51dc0c`, 26.3.0-devel, com fonte em [`mesa/`](../../../mesa/). O caminho exato BC4/BC5/BC6H/BC7 usa os kernels e o controlador Quasar. Os carriers experimentais BC3/EAC continuam opt-in e conservam código JimVulkan; outras contribuições dele também permanecem. Tabelas e licenças Mesa/Intel são preservadas.

Passaram 151 registros nativos, 40 pares de materiais contra referência CPU e 300 mil blocos BPTC no host. A build limpa reproduziu código/dados, com diferença somente na nota GNU de build ID. [Evidências, números e limites](../../../data/devices/SM-S926B/2026-10-15-own-bcn/README.md).

O ensaio sintético de upload frente à v0.4.0 teve medianas BC4 6,5% mais lenta, BC5 9,8% e BC7 11,2% menores em tempo. DVFS automático; não comprova ganho de FPS em jogos. Os seis carriers comprimidos continuam apresentando perdas e não fazem parte dos PASS do caminho exato.

- `Quasar-v0.4.1-own-bcn.zip`: pacote AdrenoTools entregue ao Download, SHA-256 `1b7de811a46994a1237432ada1aa076932b9ebe5666764d062fcc51dc763f7c4` conferido no celular.
- `Quasar-v0.4.1-own-bcn-source-evidence.zip`: fonte, inputs, licenças e evidências públicas.
- [`package-validation.json`](package-validation.json): identidade do binário, dependências e verificações.
- [`source-profile.json`](source-profile.json): 13.009 inputs da build, cache ABI v9.
- [Reprodução](../../../quasar/radv-integration/vendored-mesa-own-bptc-20261015/README.md).

Instalado em diretório separado e selecionado no contêiner 1, com backup da configuração. O contêiner 2 permaneceu com a seleção anterior. [Registro sanitizado](../../../data/devices/SM-S926B/2026-10-15-own-bcn/public/deployment.json). Jogos, CTS, scanout físico e DX11/DX12 pelo Wine não foram certificados. [Resultados e limites do laboratório Windows](../../../docs/investigations/own-bcn-runtime-20261015.md).
