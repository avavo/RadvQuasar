# perf6 — perf5 + revisão de memória (0037), experimental

`AMD_RADV_Quasar_v0.2.5_perf6.zip` = [perf5](../perf5/README.md) +
[0037 memória](../../../quasar/radv-integration/mesa-26.3-devel/memory-path-20261006/README.md).

O 0037 move o cache de shader do driver para um diretório que sobrevive às aberturas (`$HOME/.cache`; o
Winlator apaga o `usr/tmp` a cada início). Também passa a mostrar no log as recusas de alocação do MEMGUARD.

| Item | Valor |
| --- | --- |
| ZIP | 4.212.239 bytes, sha256 `a58fdf834bdceea5db4106f921bbace332d57b384272751a097f73c4410d0ae0` |
| `vulkan.quasar.so` | 18.356.264 bytes, sha256 `5207a51d2c83d1a9965b3bdc430760821635c3a5a6032f0aed52f41f46c8647c` |
| Onde | `C:/Users/usuario/Downloads/` e `/sdcard/Download/` (só copiado, não instalado) |

Linhas novas no log do launcher: `radv: Xclipse shader cache dir=...` e, se houver,
`radv: Xclipse MEMGUARD refused ...`. A primeira abertura compila tudo; as seguintes reaproveitam.
Knobs: os mesmos do perf5. **Não testado no aparelho.**
