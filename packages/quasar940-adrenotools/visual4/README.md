# visual4 — captura da textura do passe 20ff (diagnóstico)

`AMD_RADV_Quasar_v0.2.3_visual4.zip`: 0001–0022 + diag6 + visual1–3 + o
[addon visual4](../../../quasar/radv-integration/mesa-26.3-devel/cuphead-visual4-20261003/README.md).
Instrumento de diagnóstico, não fix. Copia de forma limitada o conteúdo bruto da segunda
textura do passe `20ff…`. Essa captura mostrou bytes com estrutura de bloco BC3 numa
imagem lida como RGBA8, o que levou à causa
([RESULTS](../../../data/devices/SM-S926B/2026-10-03-cuphead-bcn-layer-14/RESULTS.md)).
Substituído pelo visual5 para uso.
