# perf3 — perf2 + revisão do lado CPU (0034), experimental

`AMD_RADV_Quasar_v0.2.5_perf3.zip` = [astc1](../astc1/README.md) (0001–0032, esperas modo 1) +
[0033 ADPF](../../../quasar/radv-integration/mesa-26.3-devel/adpf-hints-20261006/README.md) +
[0034 caminho de CPU](../../../quasar/radv-integration/mesa-26.3-devel/cpu-path-20261006/README.md).

O principal do 0034: o present (submit vazio do Wrapper) não espera mais a GPU terminar o quadro, só a
fence existir, como no lt2. Também tira trabalho de log e contenção de cache da gravação de cada draw.

| Item | Valor |
| --- | --- |
| ZIP | 4.211.552 bytes, sha256 `65a0cd3fef62794ada16804acee63c242b48f087740de40b6d3e4e9b5bebaded` |
| `vulkan.quasar.so` | 18.355.064 bytes, sha256 `df0ee82e6448c1d38230eafa370c967c35276ae68dad7c2edce4f73d2518a269` |
| Onde | `C:/Users/usuario/Downloads/` e `/sdcard/Download/` (só copiado, não instalado) |

`RADV_XCLIPSE_ADPF=0` desliga só o ADPF. **Não testado no aparelho.** Se o perf3 der erro e o perf2 não,
o suspeito é o guard de sincronização (item 1 do 0034).
