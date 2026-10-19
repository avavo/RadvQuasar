# Miles Morales: memória, BC storage alias e BC5 ASTC 3D — 18/10/2026

Atualização documental de 19/10: [configuração completa e padrões](../bcn-configuration.md),
[revisão do r2 e pendências de cópias/avaliador](mm-memory-r2-review-20261019.md).
O resultado histórico 96/96 abaixo usa os critérios do avaliador existente;
a revisão diferencia perdas aceitas, comparação exata e falhas do gate.

Aparelho SM-S926B (Xclipse 940, 11 GB), Winlator vanilla, FEX 2610, DXVK 3.1.1 gplasync +
vkd3d-proton 3.0.1, 1280x720, gráficos do jogo todos no mínimo (registro `Graphics`: texturas 0,
RT desligado). Evidência bruta em `artifacts/spiderman-mm-adb-20261018/` (local); derivados revisados
em [reports/spiderman-mm-20261018](../../reports/spiderman-mm-20261018/) (controles, tamanhos de imagem
e resumos dos traces das runs 04–06).

## O "crash" é o Android matando o Winlator

Em todas as quedas o `lmkd` recolheu `com.winlator.vanilla` em primeiro plano
(`oom_score_adj 0`, "min2x watermark is breached even after kill" / "swap is low"). O jogo não
lança exceção e as pastas `crs` do crash reporter ficam vazias. Uma queda inicial (21:31) foi o
próprio Winlator encerrando; outra (run01) foi um `force-stop` meu.

`/sys/kernel/gpu/mem_info` por PID: o jogo segura ~5,4–5,6 GB de memória de GPU já no menu
principal; o processo fica com 0,1–0,5 GB residentes e 3,4–3,8 GB no swap (RAM Plus de 16 GB),
com ~6 mil page faults/s ao balançar. A GPU fica 4–67% ocupada nesse trecho: o FPS em movimento é
limitado por swap e pelo teto térmico (SIOP baixou CPU grande para 1,9 GHz e GPU para 252–545 MHz
com AP a 63–66 °C e o carregador USB a 55 °C), não pela GPU.

## Onde vai a memória (trace `RADV_XCLIPSE_MEMORY_TRACE`)

Menu principal, driver R4-RE4-Auto padrão (run04): 5,34 GB vivos, 3,50 GB em imagens. BCn
emulado = 375 MB do bloco original + 1.418 MB decodificados. BC7→RGBA8 879 MB, BC6H→RGBA16F
552 MB em 31 imagens, BC4→BC3 285 MB. O jogo aloca pools fixos de 800 e 512 MB e ~1,6 GB em
blocos de 16/32 MB do vkd3d; textura menor faz caber mais textura nos mesmos pools.

| run | opções | GPU do jogo ~200 s | queda |
|---|---|---|---|
| 04 | padrão | 5,51 GB | lmkd aos 233 s (menu) |
| 05 | RGB9E5 + reserva 2 GB | 5,41 GB | lmkd aos 304 s |
| 06 | + `QUASAR_BCN_COMPRESSED=2` | 4,84 GB | ~12 min em primeiro plano; morto só em segundo plano |

## Dois bugs: o alias de armazenamento BC nunca ativava

`RADV_XCLIPSE_BC7_ALIAS` / `RADV_XCLIPSE_BC5_ALIAS` deveriam guardar o carrier no mesmo
armazenamento do bloco original (BC7 e BC3 têm blocos de 16 bytes). Nunca funcionou:

1. `quasar_image_share_bc_storage` lia `image->planes[1].format`, que `radv_image_reset_layout`
   zera e só é atribuído depois do layout do plano 1. Agora o formato é derivado na hora.
2. `xclipse_bc5_alias`/`xclipse_bc7_alias` eram calculados antes de `emulate_bc` ser definido,
   portanto sempre falsos. O cálculo foi movido para depois.

`vk-bcn-image-size` (BC7 4096², 13 mips): padrão 106,75 MiB; BC3 sem alias 42,75; BC3 com alias
21,375.

## BC5

BC5 UNORM continua no carrier ASTC 4x4 também em `QUASAR_BCN_COMPRESSED=2`; EAC RG11 só com
`QUASAR_BC5_ASTC=0`. Imagens 3D de BC5 ganharam uma variante 3D do encoder ASTC
(`quasar_carrier_astc5_3d`) e usam ASTC por padrão (`QUASAR_BC5_ASTC_3D=0` volta para RG8). A cena
`volume` deu o mesmo perfil de erro do array 2D (máx. 18 em R/G, B/A exatos). O formato ASTC
nativo continua não anunciado para imagens 3D da aplicação.

## Controles do pacote 0.4.6 MM Memory

Primeira entrega (`2596e9b9…`): 96 casos, 92 PASS, 2 limites do alias (`blockcopy`) e 2 cenas sem
suporte no harness (`linear` em BC7 sRGB).

r2 (`14cb1613…`) cobre esses quatro casos nos controles existentes:

- Blocos crus copiados de uma imagem com alias para uma imagem não-BCn levam a marca do carrier
  (época única por gravação, atômica). Voltando para uma imagem com alias na mesma gravação, sem
  draw, dispatch, trace rays, clear de cor ou render pass no meio, não são decodificados de novo.
  O seletor preserva a conversão quando a marca não se aplica. A marca ainda é por imagem inteira,
  sem distinguir regiões/mips; cópias parciais mistas são uma pendência da revisão de 19/10.
  Leitura de blocos crus pela CPU, ou cópia via buffer, ainda devolve BC3.
- A sonda aceita `linear` em sRGB: os texels já são convertidos para linear antes do bilinear, e a
  quantização de 8 bits fica dentro da tolerância de 1 nível já usada.

`run-spiderman-alias-controls.sh` + `evaluate-spiderman-alias-controls.py`: 96/96 PASS, contadores de
falha da GPU inalterados ([resultado](../../reports/spiderman-mm-20261018/controls-final2.json)).
A revisão dos logs encontrou 50 saídas 0 e 46 saídas 1, todas com resultados; as saídas 1
incluem perdas aceitas, não identidade com o BCn original. O avaliador tem caminhos de falso PASS
reproduzidos no host e não limita o erro RGB9E5/EAC. FPS do jogo e CTS completo não foram medidos
com este binário. Consulte a revisão para o alcance exato da evidência.

## XVKD3D (souza60029-wq/XVKD3D @ b90bcfd)

Revisado sem executar. O "fix de RAM" é um `vkDeviceWaitIdle` no vkd3d antes de destruir a
swapchain. No Winlator a swapchain pertence ao Wrapper; o driver só recebe os frees depois, e o
kernel já libera a memória quando o trabalho pendente termina. No Miles Morales a swapchain é
recriada uma vez, na abertura, então não explica o OOM. O workaround dele só liga sozinho com
`vendorID 0x144d`; o Quasar informa 0x1002, então exige `VKD3D_CONFIG=esx_xclipse_workarounds`.
Os demais itens (RT pipeline libraries, log de formato) não tratam memória. Nada foi copiado.

## Como usar no Miles Morales

```
QUASAR_BCN_COMPRESSED=2
QUASAR_BC6H_RGB9E5=1
RADV_XCLIPSE_BC7_ALIAS=1
RADV_XCLIPSE_MEMORY_RESERVE_MB=2048
```

BC5 UNORM já usa ASTC sem declaração extra. `RADV_XCLIPSE_BC7_ALIAS=1` exige
`QUASAR_BCN_COMPRESSED=2`. Para manter BC4/BC5 SNORM exatos nesse modo, use também
`RADV_XCLIPSE_BCSNORM_EXACT=1`; para preservar BC7 sRGB em RGBA8, use
`RADV_XCLIPSE_BC7SRGB_RGBA8=1`. A reserva de orçamento não é uma alocação física de RAM.

BC7→BC3 e RGB9E5 perdem qualidade (BC3 tem erro médio ~19/255 nos padrões aleatórios da sonda).
A qualidade em texturas reais e a estabilidade do r2 no jogo continuam sem medição controlada.
Evitar carga USB durante o jogo reduz a fonte adicional de calor observada nessas sessões;
a resposta de SIOP depende das condições do aparelho.
