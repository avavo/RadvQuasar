# Quasar-v0.1.9-diag4-uf0

Experimento ARM64/API34, não fix confirmado. Mesmo diag3-avail + reset observer do
[UF1](../0019-diag4-uf1/README.md), mas **sem user fence somente no GFX do Xclipse 940**.
Compute, timeouts, shaders/PM4 e série de produção não mudam.

ZIP `AMD_RADV_Quasar_v0.1.9-diag4-uf0.zip`, 4 409 675 bytes,
SHA-256 `bd42a8f06cd12ab30d1b13f6ec7a6f55562a18b30713d2dc0a64dba0e9808cd9`.
SO 18 301 504 bytes, SHA-256 `b95cf37d9c1ab10a79f3f1e85a33de17302fb72dd428c2276ec00fa58989cabd`.
ZIP na pasta Downloads do PC e Download do S926B, hashes conferidos.

Nativo: 220/220 = 0019, triângulo 3/3, AHB 14/14, imports/image-memory PASS, sem novo GTO.
**Cuphead TESTED / FAIL**: PID23037, GTO +25 no sampler (108→133), reset capturado sem GUILTY;
stalls/TDR persistem. Não é correção suficiente. GTA/UF1 equivalente NOT TESTED.
Manter demais configurações em qualquer controle subsequente.
Não misturar alteração de driver com variável de DXVK, BCn, DCC, memória ou runtime.
[Relatório e coleta](../../../data/devices/SM-S926B/2026-10-02-cuphead-memsync-08/RESULTS.md).
