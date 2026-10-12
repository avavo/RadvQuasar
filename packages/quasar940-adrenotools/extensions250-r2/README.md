# Quasar v0.2.5 extensions250-r2 — candidato

`extensions250-r1` mais o
[0046](../../../quasar/radv-integration/mesa-26.3-devel/wrapper-bcn-memory-20261009/README.md).
O ICD corrige a consulta antecipada do tamanho das texturas emuladas pela
camada BCn antiga do Winlator. Nenhuma biblioteca do launcher acompanha o ZIP.

**Resultado RE2 DX12:** o driver passou pelo erro `Heap too small for the texture`
com a camada original, mas congelou sozinho durante a inicialização. Com
`present_wait` desligado e as três opções TSO do FEX ligadas, chegou ao menu e
o usuário confirmou o funcionamento. [Ajustes necessários](RE2-DX12.md).
Uma abertura foi confirmada; repetição das aberturas e correção das texturas
BC4–BC7 ainda não foram validadas.
[Investigação](../../../data/devices/SM-S926B/2026-10-09-re2-dx12-39/RESULTS.md).

ZIP nos Downloads do PC e do S926B: `AMD_RADV_Quasar_v0.2.5_extensions250-r2.zip`,
4.398.906 bytes, SHA256
`f9987feb63bb14035a673a1f830f62fed42ae52dd20853694bbebe68616a655b`.
ICD: 18.275.328 bytes, SHA256
`4333aab7aa648c0e47040dca9b37eb3f036d41e7b344e3abe6f7ac683d060128`.

Testes de memória: 408/408 com a camada original e 408/408 com as emulações
externas desligadas. Desativar o contorno: `RADV_XCLIPSE_BCN_MEMORY_COMPAT=0`.
O arquivo `libbcn_layer.so` instalado voltou ao hash original `6ab82018…`.
