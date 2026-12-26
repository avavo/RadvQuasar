# Quasar BC7 ASTC8 Experimental — 19/10/2026

Pacote experimental com **`QUASAR_BC7_ASTC_8X8=1`**, desligado por padrão.
O ZIP e o TXT foram colocados em Downloads no computador; o TXT também está
incluído no ZIP. Os binários de entrega ficam locais, conforme a política do repositório.

ZIP e TXT também foram copiados para `Download` do celular, com SHA-256 conferido.

- ZIP: `Quasar-BC7-ASTC8-Experimental-20261019.zip`.
- [TXT da variável](Quasar-BC7-ASTC8-LEIA-ME.txt).
- [Metadados](meta.json), [validação focada](validation.json), [hashes do pacote](package-validation.json).
- [41 processos do binário final e decoder Arm](../../../docs/reports/bc7-astc8-20261019/README.md).
- [Configuração, precedência e limites](../../../docs/investigations/bc7-astc8-option-20261019.md).
- [Avisos e licenças](THIRD_PARTY_NOTICES.txt).

BC7 UNORM/sRGB 2D/3D pode usar ASTC 8×8 no Xclipse 940. Os blocos originais
permanecem; os defaults e os demais BCn mantêm seus seletores.
O requisito medido de uma imagem 4096² cai de 80 para 20 MiB, ou de 106,75
para 26,75 MiB com 13 mipmaps. Há perdas de qualidade, principalmente em
conteúdo de alta frequência; testes de jogos/FPS continuam pendentes.
Este pacote é separado do MM Memory r2 entregue anteriormente.

Biblioteca SHA-256: `32fed8c3d69cb87cca29a3d3c23de3f37f0bb654e098351268de601f6918ccbb`.
ZIP SHA-256: `04c715489be190da3d401f660a83de861e50a874e9ea961519b102121f6885c1`.
