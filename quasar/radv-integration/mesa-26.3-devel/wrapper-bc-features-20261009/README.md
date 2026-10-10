# 0045 — BC4–BC7 em FormatProperties2/3 iguais à resposta do Wrapper

Aplicar depois de 0001–0044 do extensions250 (`--profile extensions250-r1`).
Motivo: o RE2 DX11 parava em `createShaderResourceView failed` (BC7_UNORM).
[Evidência](../../../../data/devices/SM-S926B/2026-10-09-re2-bc7-srv-38/RESULTS.md).

O Wrapper do Winlator emula BC4–BC7 (`WRAPPER_EMULATE_BCN` > 0, padrão 3) e
anuncia isso na consulta legada (`0x9401`) e na consulta de imagem, mas repassa
`vkGetPhysicalDeviceFormatProperties2` ao ICD. O ICD informa 0 para esses
formatos: o 940 não decodifica BC4–BC7 (0015; confirmado nesta rodada, a leitura
nativa volta zero). O DXVK 2.x só lê `VkFormatProperties3`, então criava a
textura e recusava a SRV.

O 0045 só atua com estas condições juntas: Wrapper carregado (mesma detecção do
0024), emulação própria desligada e `WRAPPER_EMULATE_BCN` > 0. Aí o ICD repete
`0x9401` (SAMPLED | BLIT_SRC | FILTER_LINEAR | TRANSFER_DST) em Properties2 e
Properties3, só para BC4–BC7. A consulta interna do RADV, as listas de modifiers
e a consulta de imagem não mudam.

| Caso | Efeito |
| --- | --- |
| BC1–BC3 | Nenhum: continuam nativos (`0x1d401`) |
| ICD direto, sem Wrapper | Nenhum |
| `RADV_XCLIPSE_BC_EMULATION=1` | Nenhum |
| `WRAPPER_EMULATE_BCN=0` | Nenhum |
| `RADV_XCLIPSE_WRAPPER_BC_FEATURES=0` / `debug.radv_xclipse_wrapper_bc_features=0` | Desliga o 0045 |

Linha no log: `radv: Xclipse 940 BC4-BC7 FormatProperties2 = Wrapper legacy answer: on (...)`.

**Resultado no jogo:** a SRV passa e o RE2 abre, mas as texturas BC4–BC7 saem
erradas. Quem converte esses formatos é a camada BCn instalada no Winlator
vanilla, uma versão antiga sem `copy2`. Isso fica fora do driver; veja a
[camada 0003](../../../../packages/bcn-layer/README.md).
