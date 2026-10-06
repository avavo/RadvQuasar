# v0.2.5-geom8 — BC4–BC7 corrigidos no driver

`AMD_RADV_Quasar_v0.2.5_geom8.zip`: apenas `meta.json` e `vulkan.quasar.so`.
Composição: geom7 (0001–0029) + [0030 e 0031](../../../quasar/radv-integration/mesa-26.3-devel/bcn-decode-20261005/README.md).
Sem recorder, serialização diag6 ou `libbcn_layer.so`. Preserva scratch, PWS,
lifetime e desativação do prefetch do geom7.

BC4/BC5 UNORM e SNORM, BC6H unsigned/signed e BC7 UNORM/sRGB são decodificados
pelo próprio Quasar. Ligado por padrão no 940: não exige variável no launcher.
BC1–BC3 continuam nativos. Não precisa instalar a camada experimental do geom3.

[Validação e limites](../../../data/devices/SM-S926B/2026-10-05-bcn-0030-28/RESULTS.md):
540/540 casos no S926B (276 emulados + 264 nativos exatos Samsung), geometria
10/10. Regressão: 219/220 arquivos antigos idênticos; o único diferente é a
prancha BC, pois agora desenha os seis formatos antes indisponíveis. Oito
células nativas continuam idênticas; não se sobrescreve o gabarito antigo.
RDR2 testado depois: usuário relata mesmo visual/FPS do lt2, sem melhora.
Não recebe PASS de jogo da matriz nativa. [Logs](../../../data/devices/SM-S926B/2026-10-05-rdr2-benchmark-geom8-perf1-30/RESULTS.md).
Não há promessa de eliminar todo artefato do RDR2 ou melhorar FPS. O plano
RGBA8 de BC7 ocupa mais memória que a recodificação BC3 anterior, agora retirada.

Importe o ZIP e selecione este driver explicitamente. Não altere DXVK, resolução
ou outras configurações junto com o driver no primeiro A/B.

Controle diagnóstico: `RADV_XCLIPSE_BC_EMULATION=0` desliga os formatos emulados
e deixa `textureCompressionBC` falso; não é um modo funcional equivalente.

[Desempenho](../../../data/devices/SM-S926B/2026-10-05-performance-0031-29/RESULTS.md):
o decoder BC4/BC5 melhorou nas sondas; BC7 não mostrou ganho. O modo seguro 1
de esperas após draw permanece default. [perf1](../perf1/README.md) é um A/B
separado do modo 2, não uma promoção silenciosa de estabilidade.
