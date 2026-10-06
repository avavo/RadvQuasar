# perf6 — perf5 + revisão de memória (0037), experimental

**Revisado em 2026-10-06:** este ZIP original permanece preservado, mas não
está livre de bugs. A auditoria encontrou lifecycle/concorrência e escopo
do ADPF herdado do 0033; corrigidos no [perf6-r1](../perf6-r1/README.md).
[Achados e testes](../../../data/devices/SM-S926B/2026-10-06-perf6-audit-34/RESULTS.md).

**Atualização de jogo:** Cuphead neste pacote original está **TESTED / FAIL visual**
no Winlator vanilla. ID Samsung forçado não resolveu: a camada BCn instalada
seleciona pelo nome Xclipse, que faltava na identidade Quasar. O
[perf6-r2](../perf6-r2/README.md) complementa o 0024 sem alterar shaders/BCn nativo;
[A/B causal e controles](../../../data/devices/SM-S926B/2026-10-06-cuphead-name-35/RESULTS.md).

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
Knobs: os mesmos do perf5. **Cuphead testado: FAIL visual; demais jogos/FPS não aprovados.**
