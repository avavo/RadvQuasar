# Quasar-v0.1.9-diag4-uf1

Controle ARM64/API34: diag3-avail + `STALL_CTX` para consultar reset do contexto durante stall.
Mantém o user fence GFX do Quasar. Fora da série de produção 0001–0019, não fix confirmado.
Comparar com [UF0](../0019-diag4-uf0/README.md), que omite esse chunk somente no GFX do 940.

ZIP `AMD_RADV_Quasar_v0.1.9-diag4-uf1.zip`, 4 409 622 bytes,
SHA-256 `90209cffdc6575e3070269482171f4ded244fe33b48a7cfcd4d56357328b2d1c`.
SO 18 301 472 bytes, SHA-256 `d82042d9324234d692ec74e1b7c34dd966a38a7d6ec621b0a93fd7ab6a632dbc`.
ZIP na pasta Downloads do PC e Download do S926B, hashes conferidos.

Nativo: 220/220 = 0019, triângulo 3/3, AHB 14/14, imports/image-memory PASS, sem novo GTO.
Cuphead/GTA **NOT TESTED**. Manter configurações/carga idênticas, trocar só ICD.
[Resultados e addon](../../../data/devices/SM-S926B/2026-10-02-cuphead-memsync-08/RESULTS.md).
