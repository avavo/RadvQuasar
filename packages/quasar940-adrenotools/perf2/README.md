# perf2 — astc1 + dicas ADPF (0033), experimental

`AMD_RADV_Quasar_v0.2.5_perf2.zip` = [astc1](../astc1/README.md) (0001–0032, esperas modo 1, ASTC opt-in
desligado) + [0033](../../../quasar/radv-integration/mesa-26.3-devel/adpf-hints-20261006/README.md).
**Não é o perf1** (o perf1 mudava as esperas por draw e falhou no RDR2). O perf2 não mexe em esperas.

O driver informa ao Android o orçamento de quadro (padrão 30 fps) e as threads mais ocupadas do jogo,
para o sistema subir os clocks e usar os núcleos grandes em vez de deixá-los ociosos.

| Item | Valor |
| --- | --- |
| ZIP | 4.210.694 bytes, sha256 `304ca74c5ce1d6841c0dd7b42956984cca084987d6e94d394e0f3b9eef61c91d` |
| `vulkan.quasar.so` | 18.359.264 bytes, sha256 `aef386400b444dcb6989c65caa38620ac159fda1648761c5a587bab1e94190ac` |
| Onde | `C:/Users/usuario/Downloads/` e `/sdcard/Download/` (só copiado, não instalado nem selecionado) |
| Build | `quasar/build-perf2-package-20261006/` ([manifest](../../../quasar/build-perf2-package-20261006/package-manifest.json), privado) |

Desligar sem trocar de driver: `RADV_XCLIPSE_ADPF=0` nas variáveis do container. Mudar o orçamento:
`RADV_XCLIPSE_ADPF_FPS=40`, por exemplo.

**Estado:** compilado e empacotado; **sem teste no aparelho** (pedido do usuário). Não afirmar ganho de
FPS antes de rodar. A primeira linha a procurar no log do launcher é `radv: Xclipse ADPF on: ...`.
