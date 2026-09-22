# Caminho gráfico no Xclipse 940 — tabela de evidência

Atualizado em 2026-09-21. Aparelho: SM-S926B (`RQCWC05E23D`), `s5e9945`,
`chip_rev=0x02600200`, `model=940`, `gfx_level=13` (GFX10_3) com
`gfx11_shader_core=1` e `desc_gfx_level=14` (GFX11).

Estados: `PROVEN` (medido no aparelho), `IMPLEMENTED` (existe, não provado),
`ANALYZED` (lido no código/trace, não executado), `UNKNOWN`, `UNSUPPORTED`.

Nada aqui é `PROVEN` sem uma linha de saída do aparelho que o sustente.

## 1. O achado principal

**O acesso a imagens por descritor retorna zeros neste aparelho, com o RADV/ACO
padrão.** Buffers funcionam. Isso é anterior a qualquer coisa gráfica: não é
vertex shader, render pass, estado de rasterização, PM4 nem registrador de
pipeline.

O primeiro triângulo falhava por isso, e falhava **também com o ACO** — não é
uma limitação do compilador Quasar.

## 2. Matriz de evidência

| # | Comportamento | Estado | Evidência no aparelho |
| --- | --- | --- | --- |
| 1 | Submissão gráfica executa (fila 0, `qf=0`) | `PROVEN` | `command_status_word=0x12345678` em todos os modos |
| 2 | `vkCmdFillBuffer` (CP DMA) escreve | `PROVEN` | mesma palavra, sem render pass nem pipeline |
| 3 | Escrita GPU em **buffer** | `PROVEN` | `fill` + compute SSBO (matriz compute) |
| 4 | Escrita GPU em **memória de imagem** via buffer aliado | `PROVEN` | `image_direct nonzero_bytes=16384 first=204080ff` |
| 5 | Leitura GPU de **memória de imagem** via descritor de **buffer** | `PROVEN` | `black_pixels=4096` — 4096/4096 corretos |
| 6 | Leitura GPU via descritor de **imagem** | `UNSUPPORTED` | `image_read_back nonzero_bytes=0 of 16384` com a memória cheia |
| 7 | `loadOp=CLEAR` do render pass tem efeito | `UNSUPPORTED` | `image_direct nonzero_bytes=0` após o render pass |
| 8 | `vkCmdClearColorImage` tem efeito | `UNSUPPORTED` | `image_direct nonzero_bytes=0` (meta shader) |
| 9 | `vkCmdCopyImageToBuffer` | `UNSUPPORTED` | `route=COMPUTE`, shader emitido, resultado zeros |
| 10 | Pipeline gráfico é criado | `PROVEN` | `vkCreateGraphicsPipelines=VK_SUCCESS`, `vertex_stride=8` |
| 11 | Layout de superfície da imagem | `PROVEN` | linear `pitch=256 size=16384`; optimal `swizzle=22 size=16384` |
| 12 | Metadata de tiling no kernel | `ANALYZED` | aplicado em optimal, pulado em linear (ver §4) |
| 13 | Draw produz pixels | `UNSUPPORTED` | `image_pixels red=0 inside_red=0 of 1152`, lido pela CPU |
| 14 | Pixel dentro do triângulo difere do de fora | `UNSUPPORTED` | `inside(32,20)=000000ff outside(0,0)=000000ff` |

## 3. Como (6) foi isolado

Três medições sobre a **mesma alocação**, no **mesmo command buffer**, na
**mesma fila**:

1. CPU escreve a imagem linear e relê: `nonzero_bytes=4096 first=000000ff`.
   A memória aceita e mantém dados.
2. `VkBuffer` ligado à **mesma** `VkDeviceMemory`, copiado pela GPU com
   descritor de buffer: `black_pixels=4096`. A GPU **alcança** essa memória.
3. A mesma memória enchida pela GPU (`0xff804020` em 16384 bytes, confirmado
   pela CPU) e lida pelo caminho de imagem: `nonzero_bytes=0`.

O que muda entre (2) e (3) é só o tipo de descritor. Logo o defeito está no
acesso por imagem, não na memória, nem na fila, nem na submissão.

Descartados por medição:

- **swizzle/tiling errado** — produziria bytes embaralhados, não zeros; e
  `tiling=optimal` (com metadata) dá o mesmo zero;
- **metadata ausente** — optimal aplica (`Force-set ... swizzle=22`) e falha;
- **formato de descritor** — `RADV_XCLIPSE_DESCGFX` 10 e 11 medidos; 10 grava
  fora do range (`guard_violations=8`), 11 mantém as guardas e ambos leem zero;
- **`ITERATE_256`** — `RADV_XCLIPSE_TEXIT256=1` medido, sem efeito.

**Não descartado:** endereço errado no descritor. Uma versão anterior deste
documento dizia que o teste (3) o eliminava, porque a alocação estava cheia. Isso
está errado: se o descritor aponta para **fora** da alocação, ele lê outra página
zerada, e o resultado é o mesmo zero. Distinguir isso exige ler o descritor que o
hardware recebe — ver §5.

## 3b. Uma armadilha de medição, registrada

Ler o color attachment logo depois do render pass por `vkCmdCopyBuffer` a partir
de um buffer aliado **não é confiável**: o color backend escreve por caches que a
barreira usada não drena, e a mesma linha de comando produziu totais diferentes
entre execuções (`nonzero_bytes` 16384, 2304 e 4096 para o mesmo modo). Duas
conclusões intermediárias foram tiradas desses números — inclusive um "1152 × 2
bytes, logo o triângulo está lá" — e **não se sustentam**.

A leitura confiável é a CPU lendo a memória `HOST_COHERENT` da imagem linear
depois de `vkQueueWaitIdle`, contando pixels em vez de somando bytes. Feito
assim: `red=0`, `inside_red=0 of 1152`, e o pixel do centro do triângulo igual ao
de fora. O draw não produz pixels.

Regra que fica: contar o que se quer afirmar, não somar um proxy.

## 4. Sobre a hipótese "é o Android"

O Android **impõe** uma restrição real, documentada no próprio overlay: o DPU
Samsung lê `tiling_flags` do gralloc e, ao buscar um buffer de scanout como
tiled, o aparelho reinicia. Por isso `radv_BindImageMemory2` pula
`radv_image_bo_set_metadata()` em toda imagem linear.

Essa restrição explica o *skip*, não os zeros:

- a nossa imagem é offscreen (`usage=0x13`: color attachment + transfer
  src/dst), sem scanout — o DPU nunca a vê;
- com `tiling=optimal` o metadata **é** aplicado e a leitura por imagem
  continua retornando zeros.

Fica registrado como `ANALYZED`, com uma afirmação do overlay que a medição
contradiz: o comentário diz "Linear images need no metadata for the texture
unit", e a unidade de textura não lê a imagem linear. Se o metadata for a causa,
o skip é indiscriminado (não distingue offscreen de scanout) — mas o caso
optimal mostra que sozinho ele não explica.

## 5. Instrumentação

O overlay tem trace em logcat (tag `RADV_XCLIPSE`), habilitado com:

```
adb shell setprop debug.radv_xclipse_log 2
```

Um defeito encontrado: o bloco `[TEX_DESC]`, que dumparia os 8 dwords do
descritor de imagem, está dentro de `else if (gfx_level == GFX9)` e protegido
por `if (gfx_level >= GFX10)` — inalcançável. É o dump que fecharia §6, e
precisa ser movido para o braço GFX10+ de `ac_set_mutable_tex_desc_fields()`.

## 6. Próximo passo

Duas coisas, nesta ordem, ambas de leitura e nenhuma especulativa:

1. **Ler o descritor de imagem que o hardware recebe**, corrigindo o
   `[TEX_DESC]` inalcançável. É o que decide entre descritor malformado e
   endereço errado — a alternativa que §3 deixou aberta.
2. **Dump do IB** para conferir `CB_COLOR0_BASE` e vizinhos. O trace do TITAN
   regmap avisa dezenas de vezes que registradores de contexto caem em slots
   compartilhados ("Clobbers ONLY if the driver writes 0x…"), e entre os
   destinos aparecem `0x316`, `0x319` e `0x31a`, na faixa dos `CB_COLOR0_*`.
   Se a base do color buffer for escrita no slot errado, o draw escreve em
   endereço errado — o que casa com (13) e com (6).

Knobs já medidos e sem efeito, para não serem repetidos: `DESCGFX` 10/11,
`TEXIT256`, `RADV_DEBUG=nodcc`, `nofastclears`, `nodcc,nofastclears`.

Compute não foi tocado nesta investigação: as mudanças ficaram no harness
`quasar/tools/vk-triangle-offscreen.c`, e nada do ICD ou do Quasar mudou.

## 7. Reprodução

```
adb shell setprop debug.radv_xclipse_log 2
cd /data/local/tmp/quasar-gfx-20260921
QUASAR_GPU_FILL_IMAGE=1 QUASAR_LINEAR_IMAGE=1 ./gfx/vktri ./icd.so \
    ./gfx/triangle.vert.spv ./gfx/triangle.frag.spv
```

Modos diagnósticos do harness: `QUASAR_FILL_ONLY`, `QUASAR_BARRIER_ONLY`,
`QUASAR_NO_DRAW`, `QUASAR_NO_COPY`, `QUASAR_LOAD_DONT_CARE`,
`QUASAR_LINEAR_IMAGE`, `QUASAR_QUERY_PROBE`, `QUASAR_CLEAR_IMAGE`,
`QUASAR_CPU_SEED_IMAGE`, `QUASAR_ALIAS_BUFFER`, `QUASAR_GPU_FILL_IMAGE`.
