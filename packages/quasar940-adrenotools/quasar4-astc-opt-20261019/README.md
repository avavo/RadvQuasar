# Quasar ASTC Otimizado Experimental — 19/10/2026

ZIP e [TXT de configuração](Quasar-ASTC-Otimizado-LEIA-ME.txt) entregues em
Downloads do computador, com hashes conferidos. Não houve transferência para
o celular nem uso de ADB. A biblioteca é a mesma build otimizada do commit
`f4d0781008159bd62fc8cdfbd29f9f11c724fba6`.

- ZIP: `Quasar-ASTC-Otimizado-Experimental-20261019.zip`, 5.177.735 bytes.
- SHA-256 ZIP: `8912b166703f85c365890f00578e199c50028a9d198b078e4d3dd5e81d516d96`.
- SHA-256 biblioteca: `be9474f98cf080e0bfdc4b9dc2e134dfbf9e9df5d18168c304b9960869a1de7a`.
- [Metadados](meta.json), [escopo de validação](validation.json),
  [hashes do pacote](package-validation.json) e [entrega](delivery.json).
- [Build e evidência host](../../../docs/reports/astc-optimization-20261019/README.md),
  [análise e tempos](../../../docs/investigations/astc-optimization-20261019.md).
- [Avisos e licenças](THIRD_PARTY_NOTICES.txt).

Inclui BC5 UNORM→ASTC 4×4 otimizado e BC7→ASTC 8×8 opcional otimizado.
O BC5 vem ligado; BC7 8×8 continua desligado por padrão. Para combinar a opção
BC7 com RGB9E5 em BC6H unsigned, bastam:

```ini
QUASAR_BC6H_RGB9E5=1
QUASAR_BC7_ASTC_8X8=1
```

BC6H signed mantém RGBA16F. `QUASAR_BCN_COMPRESSED=2` é dispensável para essa
combinação: BC4 UNORM→BC3 e BC5 UNORM→ASTC já são padrão. O modo 2 também
seleciona EAC para BC4/BC5 SNORM; pode ser omitido ou substituído por `1`.
Valores explícitos em container, atalho ou propriedades podem substituir defaults.
Reabra completamente o jogo após alterar a configuração.

Esta é uma entrega experimental **validada somente no host e na build**:
1.310.720 blocos BC5 e 65.792 BC7 com saída anterior idêntica, decoder Arm,
oito compilações SPIR-V validadas e build Android fresca de 877 etapas.
Não se reutilizam resultados GPU da biblioteca ASTC8 anterior. Qualidade em
jogos e ganho de GPU/FPS desta biblioteca não foram medidos. A compressão
continua com perdas, e BC6H→ASTC HDR não está incluído.

O [empacotador específico](../../../quasar/scripts/package-astc-optimized.py)
exige os hashes e a evidência desta build. Os gates dos empacotadores anteriores
e de releases permanecem separados. O registro de build anterior conserva
`new_zip_delivered=false`, pois precede esta solicitação de entrega; os registros
deste diretório documentam a entrega posterior. Binários ficam locais.
