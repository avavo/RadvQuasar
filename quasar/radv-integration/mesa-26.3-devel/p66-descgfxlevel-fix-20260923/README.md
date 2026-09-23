# P6.6 — vkCmdCopyImageToBuffer / leitura de imagem por descritor corrigida (2026-09-23)

## O que este patch faz

`0004-p66-descgfxlevel-fix.patch` aplica sobre `0001-xclipse940-quasar.patch` +
`0002-p63-ctxinit940-BREAKTHROUGH.patch` + `0003-p65-colorexp-fix.patch` (nessa
ordem, num checkout limpo do commit base
`e1f3f372c4a661cd0e71a0cdafc4d469d56ecf35`). Um único arquivo,
`src/amd/common/ac_descriptors.c`:

1. Move um bloco de log `[TEX_DESC]` (dump dos 8 dwords do descritor de
   textura) de dentro de `else if (info->gfx_level == GFX9)` — onde estava
   protegido por um `if (info->gfx_level >= GFX10)` interno que nunca podia
   ser verdadeiro ali, código morto — para o ramo `>= GFX10` real. Esse
   defeito já estava registrado em `graphics-evidence.md` seção 5 desde
   antes do P6: "é o dump que fecharia §6, e precisa ser movido". Só leitura,
   sem mudança de comportamento.
2. **A correção real**: dentro de `ac_build_gfx10_texture_descriptor()`
   (chamada para qualquer imagem GFX10/10.3/11, que é o nosso caso), dois
   pontos passam a usar `info->desc_gfx_level` em vez de `info->gfx_level`:
   - a escolha de tabela de formato em `ac_get_gfx10_img_format()`
     (`gfx10_format_table` vs `gfx11_format_table`);
   - o condicional que decide em quais dwords `MAX_MIP`/`MIN_LOD` são
     escritos (`S_00A004_MAX_MIP_GFX11`/`S_00A014_MIN_LOD_LO_GFX11` vs
     `S_00A004_MIN_LOD`/`S_00A014_MAX_MIP`).

## A causa: FORMAT do descritor de textura calculado com a geração errada

Reativado o log `[TEX_DESC]` (item 1 acima) e capturado o descritor real que
uma leitura de imagem via `VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE` monta para uma
imagem `R8G8B8A8_UNORM` 64×64 linear:

```
desc[0]=0x01001100 desc[1]=0xc3800080 desc[2]=0x000fc00f desc[3]=0x90000fac
desc[4]=0x00000000 desc[5]=0x00400000 desc[6]=0x00000000 desc[7]=0x00000000
```

Decodificado campo a campo com as próprias macros `S_00A0*_*`/`G_00A0*_*` do
driver (`data/devices/SM-S926B/.../raw/p66/tex-desc-before.txt` tem a tabela
completa): **todo campo bate exatamente com o esperado** — endereço (`desc[0]`
e `BASE_ADDRESS_HI` batem byte a byte com `va>>8`/`va>>40`), `WIDTH=64`,
`HEIGHT=64`, `TYPE=SQ_RSRC_IMG_2D`, `DST_SEL` identidade R,G,B,A — **exceto
um**: `FORMAT_GFX10 = 0x38 = 56`.

`56` é `V_008F0C_GFX10_FORMAT_8_8_8_8_UNORM` — o código correto **para um
GFX10.3 real**. Mas este chip (Xclipse 940) tem núcleo de shader e unidade de
textura **GFX11 reais**, que usam um enum de formato **diferente**:
`V_008F0C_GFX11_FORMAT_8_8_8_8_UNORM = 42 = 0x2A`. As duas tabelas
(`gfx10_format_table`/`gfx11_format_table`, `gfx10_format_table.c`, geradas)
atribuem códigos numéricos diferentes ao mesmo formato de pixel. O código
`56` na frente de uma unidade de textura GFX11 real corresponde a outro
formato (ou nenhum) no enum dela — a unidade de textura silenciosamente não
reconhece o formato e retorna zero.

**Isso já estava documentado e nomeado no próprio código, só não conectado a
este caminho.** `radeon_info::desc_gfx_level`
(`src/amd/common/ac_gpu_info.h`):

```c
/* The Samsung Xclipse 920 (Exynos 2200) pairs a GFX10_3 command processor and register
 * interface with a GFX11 shader core (the vendor's PAL driver calls the asic "GFX10_4").
 * Anything the shader core consumes -- the ISA, and the descriptors the texture unit reads --
 * must be built as GFX11, while state and register emission stay at gfx_level.
 */
bool gfx11_shader_core;
/* GFX11 on Xclipse, gfx_level everywhere else. Use for descriptor (V#/T#) encoding. */
enum amd_gfx_level desc_gfx_level;
```

("V#/T#" são os nomes técnicos AMD para descritor de buffer e descritor de
textura/imagem, respectivamente.) `desc_gfx_level` já era usado
corretamente para descritores de **buffer** (`radv_buffer_view.c`,
`radv_nir_lower_descriptors.c`, `radv_descriptors.h` — por isso compute
sempre funcionou, já que usa SSBOs) — mas nunca tinha sido conectado à
função que constrói descritores de **imagem/textura**. `desc_gfx_level` é
definido (`ac_gpu_info.c`) como `gfx11_shader_core ? GFX11 : gfx_level`, ou
seja, é idêntico a `gfx_level` em qualquer hardware AMD real não-Xclipse —
a correção é neutra em qualquer outro chip, sem precisar de knob.

## Confirmação: comparação direta cópia vs imagem, não só contra o triângulo ideal

`quasar/tools/vk-triangle-offscreen.c` ganhou uma nova instrumentação:
salva um snapshot da imagem (lida ao vivo via `vkMapMemory`, já provada
correta desde o P6.5) antes do `vkUnmapMemory`, e depois compara o buffer de
readback **diretamente contra esse snapshot** (`copy_mismatch`), não só
contra o padrão ideal do triângulo. Isso separa em definitivo "a cópia ainda
está errada" de "a cobertura do rasterizador está incompleta" (P6.3/P6.5,
`fs_invocations` variando 186/206/312/0 — já documentado, não é o mesmo
bug).

| | Antes do fix | Depois do fix |
| --- | --- | --- |
| `image_pixels`/leitura direta | correta (P6.5) | correta (inalterado) |
| `framebuffer_readback` (cópia) | `wrong_pixels=4096` sempre | varia com a cobertura do rasterizador |
| `copy_vs_image copy_mismatch` | não medido antes desta sessão | **`0` de `4096`, 5/5 execuções** |

5/5 execuções pós-fix, incluindo casos com `fs_invocations` diferentes
(112/186/206 — a variabilidade já conhecida), deram `copy_mismatch=0`: a
cópia é byte a byte idêntica à imagem real em todos os casos testados,
mesmo quando o *conteúdo* da imagem varia por causa da cobertura do
rasterizador. Verificado também com `QUASAR_CLEAR_IMAGE=1` (sem nenhum
pipeline gráfico — só `vkCmdClearColorImage` + a mesma cópia), separando o
bug de qualquer estado de renderização.

## Regressão

Compute P5.2 (`vk_live8.comp`/`live8_64.spv`, modo `live8`): 5/5 `PASS`,
`wrong=0`, sem crash. Controle stock: `wrong_pixels=0 first_triangle=PASS`,
sem mudança.

## O que ainda falta

A causa e a correção deste marco (`vkCmdCopyImageToBuffer`/leitura de
imagem por descritor) estão fechadas e provadas. O `wrong_pixels=0`
determinístico do teste formal do triângulo ainda depende de uma causa
**diferente e já documentada**: a variabilidade de `fs_invocations`
(186/206/112/0 — cobertura incompleta do rasterizador, P6.3 "pode ser uma
segunda condição de corrida menor, ou cobertura de scissor/viewport ainda
incompleta"). Este patch não toca nisso. Classificação deste marco:
**P6.6 BLOCKER RESOLVED / FOLLOW-UP REQUIRED** — não PASS formal do
triângulo, porque essa segunda causa está fora do escopo definido para o
P6.6.

## Evidência bruta

Em [`data/devices/SM-S926B/2026-09-22-p62-graphics-capture-01/raw/p66/`](../../../../data/devices/SM-S926B/2026-09-22-p62-graphics-capture-01/raw/p66/):
o descritor de textura decodificado campo a campo (`tex-desc-before.txt`) e
o log completo de reprodução antes/depois (`reproduction-log.txt`).
