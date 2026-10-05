# BC4–BC7 internos corrigidos — SM-S926B, 2026-10-05

Base geom7 (0001–0029), Mesa `e1f3f372`, ICD direto, sem Wrapper/layer BCn.
Continua o [diagnóstico anterior](../2026-10-05-bcn-emulation-27/RESULTS.md).
Patch: [0030](../../../../quasar/radv-integration/mesa-26.3-devel/bcn-decode-20261005/README.md).

## Causas PROVEN e A/B

1. Upload buffer→imagem enviava BCn ao decoder ETC2. Corrigir somente o
   encaminhamento e flush fez BC4/5 SNORM, BC6H e BC7 sRGB passarem. Não era
   evidência de uma falha geral do ACO ou dos planos de imagem.
2. Os carriers restantes estavam incorretos: BC4→BC3 entregava o canal em alfa,
   BC5→EAC saía zero, BC7→BC3 perdia informação (erro máximo 163/255).
   Trocar por R8/RG8/RGBA8 decodificados preservou os valores.
3. Cópia raw-blocos→BCn decodificava somente 1/16 da área: o extent usado era
   o da origem em blocos. Usar o extent convertido do destino fez o A/B passar.

Arquivos alterados: `radv_meta_copy.c`, `radv_formats.c`,
`radv_physical_device.c`, `bc_decoder.glsl`. A emulação é default somente no
940; opt-out mantido. BC1–BC3 continuam nativos. Não se força o feature BC
sem implementação, nem se muda PM4, ACO ou timeout.

## Matriz GPU do 0030

| Grupo | Resultado | Oracle |
| --- | --- | --- |
| BC4/BC5 UNORM/SNORM, BC6H UFLOAT/SFLOAT, BC7 UNORM/sRGB | **276/276 PASS** | Decoder CPU Mesa + verificações de estado |
| BC1/BC2/BC3 RGB/RGBA/sRGB | **264/264 PASS** | Readbacks Samsung byte a byte; tolerância zero |
| Contadores SGPU | GHG/GPF/GTO/GCF/GRH/GRF = 0, sem mudanças | `gpu_info` antes/depois de cada processo |

Uploads legacy, core 1.3 e KHR; tight, padding, offset, mip, tiny 1×1,
imagem→imagem, blocos→imagem, arrays, 3D, swizzle, estado compute e float.
`wrong=0`, `guard_violations=0` em todos os casos válidos finais.

BC7 UNORM é byte-exato com a CPU. UNORM RGTC/sRGB readback admitem até 1 nível
de arredondamento. BC6H float foi bit-exato, preservando valores >1 e negativos;
BC4/BC5 SNORM float preservaram negativos com diferença zero. Não confundir
uma comparação RGBA8, que limita HDR/negativos, com prova de float.

O primeiro gabarito CPU para **formatos nativos** não reproduziu a precisão
sRGB do hardware: foram preservados 108 FAILs dessa comparação, e o mesmo
problema ocorreu no controle Samsung. A comparação final exige os bytes
Samsung exatos, sem aumentar a tolerância. São erros do oracle inicial,
não pixels aceitos por flexibilização.

Logs privados: `quasar/build-bcn-0030-20261005-01/`, fases route, exact, copy,
float-state, layered, final, native-stock e native-exact. Resumos preservados
em `raw/` desta evidência. Builds de probe 02–09 registram seus inputs.

## Limites e custo

**Jogos NOT TESTED nesta rodada.** Não prova que todos os artefatos do RDR2
vêm de BCn, nem estabilidade ou ganho de FPS no jogo. Outros modelos e CTS
não validados. RAM Plus reboot anterior foi `reboot,rampluschanged`, não
falha atribuível ao 0030.

Custos aproximados original+plano, antes de alinhamento/mips: BC4 ~1,5
bytes/texel; BC5 2→3; BC7 2→5; BC6H ~9, inalterado. A correção exata aumenta
memória em BC5/BC7; não restaurar compressão com perda para esconder esse custo.

A otimização e revisão de FPS estão [separadas](../2026-10-05-performance-0031-29/RESULTS.md).

## Fechamento geom8 (0030+0031)

- Matriz inteira repetida: **540/540 PASS**, incluindo 264 nativos com bytes
  Samsung exatos. Logging com estatísticas e controle genérico: **12/12 cada**,
  preservando SNORM/HDR, sem erro de GPU.
- Geometria **10/10**; triângulo 3/3, imports, AHB e memória passaram.
- Regressão antiga **219/220 arquivos idênticos**. `tex_bc` antes pulava BC4,
  BC4S, BC5, BC6H, BC7 e BC7S; agora desenha suas doze células nearest/linear.
  Diferenças restritas a essas células (11.024 pixels); oito células BC1–BC3
  e o padding permanecem idênticos. Com emulação opt-out, a prancha inteira
  volta aos bytes antigos. Não se altera o gabarito nem se declara 220 iguais.
- Replay 31 patches/109 arquivos PASS. Mesmo aparelho e base, sem selecionar
  driver em launcher ou alterar propriedades/configurações do jogo.
