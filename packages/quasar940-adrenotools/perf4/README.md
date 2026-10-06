# perf4 — perf3 + knobs de GPU (0035), experimental

`AMD_RADV_Quasar_v0.2.5_perf4.zip` = [perf3](../perf3/README.md) +
[0035](../../../quasar/radv-integration/mesa-26.3-devel/gpu-path-20261006/README.md).
**Comportamento padrão igual ao perf3.** Muda só com as variáveis abaixo, no container:

| Variável | Efeito |
| --- | --- |
| `RADV_XCLIPSE_CBFLUSH=meta` | flush/invalidação do cache de cor só após draws internos (clear/blit), não após todo draw |
| `RADV_XCLIPSE_CBFLUSH=off` | nunca (diagnóstico) |
| `RADV_XCLIPSE_HANG_WA=2` | tira o dreno após cada draw e drena só antes dos flushes de cor/profundidade; agora funciona com PWS (no perf1 não drenava nada) |
| `RADV_XCLIPSE_ADPF=0` | desliga o ADPF do 0033 |

| Item | Valor |
| --- | --- |
| ZIP | 4.211.870 bytes, sha256 `48d472c180dd2f66f707dab3073f81c095f2e1641de737830bd97f27217e62c9` |
| `vulkan.quasar.so` | 18.355.688 bytes, sha256 `f875742e1139ff59f22785450fa128faba9c47260220d7e63d492eabb6ba1f0f` |
| Onde | `C:/Users/usuario/Downloads/` e `/sdcard/Download/` (só copiado, não instalado) |

**Não testado no aparelho.** O log do launcher mostra os valores ativos:
`hang workaround mode=`, `CB flush after draw=` e `Xclipse ADPF`.
