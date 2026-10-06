# perf6-r2 — identificação Xclipse 940 / BCn legado

`AMD_RADV_Quasar_v0.2.5_perf6-r2.zip` = [perf6-r1](../perf6-r1/README.md)
+ [0039](../../../quasar/radv-integration/mesa-26.3-devel/wrapper-device-name-20261006/README.md).
Série 0001–0039; pacote experimental, não substituir os artifacts anteriores.

Acrescenta **Xclipse 940** ao nome da GPU. A camada BCn encontrada no Winlator
vanilla identifica hardware pelo nome e não pelo driverID: `Quasar MAGELLAN`
a fazia emular BC1–BC3, com upload core quebrado. O 0024 permanece, para os
Wrappers/camadas que usam o ID Samsung. Não há mudança de shader/decode/ASTC
ou retirada das esperas seguras para esconder o sintoma.

Replay 39/114 e build Android PASS. A/B BC3/core com os componentes instalados:
16384 pixels errados antes, zero depois. Controles Samsung e regressão nativa
BC1–BC3 estão na [evidência](../../../data/devices/SM-S926B/2026-10-06-cuphead-name-35/RESULTS.md).
**Cuphead neste pacote: TESTED / FAIL visual**, em duas aberturas. O log
confirma BC3 nativo, mas o ruído permanece. A correção do predicado está
comprovada; não é uma solução completa do jogo. A causa restante é OPEN e
segue no [diagnóstico de upload](../cuphead-upload1/README.md).

Instalar/selecionar este nome novo e manter o restante igual. Não desligar a
camada globalmente: isso afetaria BC4–BC7. Não precisa trocar bibliotecas do
launcher nem ativar ASTC. Perf6 original está TESTED / FAIL visual no Cuphead;
perf6-r1 corrige ADPF, mas não tem o 0039 e não resolve o predicado por nome.
