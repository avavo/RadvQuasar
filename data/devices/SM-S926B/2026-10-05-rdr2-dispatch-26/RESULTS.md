# RDR2: primeiro hang num dispatch de compute, SM-S926B, 2026-10-05

Continuação de [0028](../2026-10-05-rdr2-preamble-0028-25/RESULTS.md). Logs integrais privados em
`quasar/build-rdr2-lt1-20261005-01/`.

## Diagnóstico `rdr2-lt1` (geom6 + recorder + marcadores + `PREAMBLE_UPDATE`)

Jogo PID 3307, 15:5x. Sem `ERR_GFX_STATE` (o diagnóstico não propaga o DEVICE_LOST), FPS a 1–0.

- **Primeiro STALL (CS 13443):** `STALL_POS after=dispatch:4 next=end:5`. O command buffer é
  pequeno: barreira (flush CB/DB PWS), `DISPATCH_DIRECT 40×23×1` (`0x2045`: wave64, `TUNNEL_ENABLE`),
  `DMA_DATA` de prefetch do shader (512 B, origem L2, destino "nowhere"), `CS_PARTIAL_FLUSH`. Shader
  8×8 threads, sem LDS, sem scratch, `PGM_LO 0x0001b1f1` (o mesmo endereço do 2º STALL do `rdr2-pws1`,
  na mesma posição do command buffer). O CS tem 244 dispatches; este é o primeiro desse shader.
- **Registradores:** `GRBM_STATUS=0xa800302c` (pipeline ocioso, sem waves), `CP_STAT=0x81038600`.
  No layout M2 do kernel, o bit 24 é `SCRATCH_RAM_BUSY`; `DMA_BUSY` (bit 22) zerado, então o CP DMA
  não está ocupado. `CP_STALLED_STAT2=0x00010000`, sem `ME_WAITING_ON_PARTIAL_FLUSH`: o ME
  provavelmente está no próprio `DISPATCH_DIRECT`, não no dreno.
- **Preâmbulos:** a única recriação depois do início foi `tess=0->1`, e veio **depois** dos dois
  primeiros STALLs. O BO de 1,6 MB do `rdr2-pws1` era o anel de tessellation, não scratch.

## Comparação com o stock

Nas capturas stock não há `CS_PARTIAL_FLUSH` nem `DMA_DATA` de prefetch (só cópias L2→L2 e
`DMA_DATA` de tamanho zero com `CP_SYNC`); o compute do stock roda em wave32 (`0xa045`). No hang do
GTA (diag8) o ME também parou logo depois de `DISPATCH_DIRECT` + `DMA_DATA` de prefetch.

## Sonda `dispatch_chain` (no formato do CS travado)

128 command buffers por submit, cada um barreira global + troca de pipeline de compute + dispatch
40×23 wave64; fence de 6 s; confere todos os elementos.

| Driver | Tempo | Submits | Dispatches | Erros | Hang |
| --- | --- | --- | --- | --- | --- |
| stock | 20 s | 2.226 | 284.928 | 0 | não |
| geom6 (prefetch ligado) | 60 s | 6.628 | 848.384 | 0 | não |
| geom7 + `RADV_XCLIPSE_PREFETCH=1` | 60 s | 7.024 | 899.072 | 0 | não |
| geom7 (0029, prefetch desligado) | 60 s | 6.546 | 837.888 | 0 | não |

O formato do command buffer sozinho não reproduz o hang.

## 0029 e diagnóstico `rdr2-lt2`

[0029](../../../../quasar/radv-integration/mesa-26.3-devel/prefetch-20261005/0029-xclipse940-no-cp-dma-prefetch.patch):
sem prefetch de shader via CP DMA no 940, como o stock (`RADV_XCLIPSE_PREFETCH=1` ou
`debug.radv_xclipse_prefetch=1` religa). Hipótese fraca: o `DMA_BUSY` zerado não aponta para o
CP DMA. Não promovido.

[`rdr2-lt2`](../../../../quasar/radv-integration/mesa-26.3-devel/prefetch-20261005/diag-rdr2-lt2.patch)
= geom6 + 0029 + recorder, com marcadores depois do pacote de dispatch (`dispatched`), do prefetch
(`prefetched`) e do dreno do 0023 (`drained`, também após cada draw), e a linha `XCLIPSE_KNOBS` com o
valor das chaves e se o jogo consegue ler as propriedades `debug.radv_xclipse_*`. Validado: STALL
controlado, `setprop` lido pelo usuário shell, geometria 10/10, `copy_barrier` e `dispatch_chain`
20 s sem erro. `AMD_RADV_Quasar_v0.2.5_rdr2_lt2.zip` (ICD `9d4b9c5e0c1dc775…`), sha256
`c15c5854a16f355af01280e2032482cd1e34ea916b14307eef3b4d3b0a832f70`, no Download do aparelho.

## RDR2 com `rdr2-lt2`: funciona (16:09–16:27)

PID 20867, `READY version=rdr2-lt2 baseline=0029`, `XCLIPSE_KNOBS hang_wa=1 pws=1 prefetch=0`
([trecho](raw/rdr2-lt2-excerpt.log)). Sessão de 1.072 s (17,9 min) passando pela entrada do
gameplay e pelo trecho em que todas as versões anteriores travavam: **GHG/GPF/GTO 158/5/153 do começo
ao fim, nenhum STALL**. A recriação de preâmbulos (`tess=0->1`) passou. O usuário relatou o jogo
funcionando, com FPS baixo (17–39 no overlay), áudio picotando e problemas visuais (abaixo).

Única diferença de comportamento para o `rdr2-lt1`, que travou no mesmo ponto: o **0029** (sem
prefetch de shader via CP DMA) e três marcadores a mais por dispatch/draw. Os marcadores não mudam
a sincronização (`WRITE_DATA` sem confirmação), mas a prova sem diagnóstico é o geom7.

## geom7 = geom6 + 0029 (produção), ICD `c7aedf1fc410983e…`

- Geometria 10/10 ([raw/geometry-geom7](raw/geometry-geom7)); `fs_scratch` `30ec87ce`,
  `scratch_waves` exatos ([raw/scratch-geom7](raw/scratch-geom7)).
- `copy_barrier` 30 s ([raw/geom7](raw/geom7)); `dispatch_chain` 60 s ([raw/chain1](raw/chain1)).
- P7.2 9/9 ([raw/p0029](raw/p0029)); Nível 1 220/220 ([raw/regression-compare.txt](raw/regression-compare.txt)).
- `host_stream` ([raw/stream1](raw/stream1)): vértices e uniform escritos pela CPU a cada quadro em
  memória mapeada, 3 quadros em voo, 20 s, ~260 mil quadros, 0 pixel errado no stock, no geom7 e no
  geom7 sem PWS; também com o tipo `HOST_CACHED|HOST_COHERENT` (15 s, 0 erro, Quasar e stock).
- Contadores sem mudança.

`AMD_RADV_Quasar_v0.2.5_geom7.zip` (só `meta.json` + `vulkan.quasar.so`), sha256
`ae5df42a818e3c6711676787c9754515f7add281ebb6c99f66e1b170eaed8cc6`, no Download do aparelho.
Na conclusão da entrega, RDR2 com o geom7 de produção ainda não estava testado.
**Adendo posterior:** o usuário testou e relatou menos FPS que lt2; o print
salvo mostra 9,3 num trecho do benchmark. Não é prova de média final nem
A/B pareado. [Comparação funcional e hipóteses](../../../../docs/investigations/rdr2-vulkan/geom7-vs-lt2.md).
"Diagnóstico equivalente" aqui significa base 0026–0029 comum, não igualdade
de performance/sincronização: lt2 também tem guard WAIT_AVAILABLE e marcadores.

## Problemas visuais abertos (prints do usuário, rdr2-lt2)

- Vegetação perto da câmera em triângulos escuros enormes e pontiagudos: **bug**. Formatos de
  vértice descartados como causa (as tabelas GFX10/GFX11 só diferem no número do formato, e o 940
  usa o do GFX11 em todo o caminho). Suspeitas seguintes: índices (offset/tipo do index buffer) ou
  dados de instância. OPEN.
- Cabelo/pelo pontilhado e cintilando: aparência do dither do RDR2 sem TAA; conferir a opção TAA.
- Sombras/luz mudando entre quadros: o personagem segura um lampião que balança; não confirmado como bug.
- Menu de pausa: idêntico em três prints de uma mesma pausa, diferente só entre aberturas
  diferentes. Não confirmado como bug.
- FPS/áudio: diagnóstico pesado e memória no limite (RAM 90%, swap de 4 GB praticamente cheio).
