# P6.9 (parte 1) — eixo D de vida útil de contexto e identificação dos BOs pós-submit (2026-09-24)

> **Correção (P6.9c, 2026-09-27, SM-S721B):** a rejeição do eixo D continua
> válida e é explicada pela causa real: o estado vinha de **fora** do processo.
> O bloco Samsung `CVC_*` não era escrito pelo Quasar e, com `CLEAR_STATE`
> no-op no MGFX, herdava o que o último cliente da GPU (o SurfaceFlinger, pelo
> driver stock) deixou — por isso nem contexto novo nem processo novo mudavam
> nada. Ver [P6.9c](../../SM-S721B/2026-09-27-p69c-01/RESULTS.md).

**Resultado: dois itens fechados, causa raiz ainda não isolada.** O eixo D da
matriz de vida útil (contexto Vulkan/kernel novo dentro do mesmo processo),
que P6.8 explicitamente deixou sem testar, foi executado e **rejeitado**
como explicação isolada. Os dois BOs que P6.8 encontrou variando pós-submit
sem os identificar foram **identificados**: são o próprio resultado do
render (imagem e buffer de readback), não metadado oculto. P6.9 continua
**ANALYZED, NOT PROVEN** — isto fecha duas hipóteses candidatas, não
encontra a causa.

## Identidade e método

- SM-S926B / Xclipse 940 / Android 16 / sem root; ADB `RQCWC05E23D`.
- ICD `icd_fbflush.so`, SHA-256
  `1798539d5e1ff09d0dc1d11d9e8ede497f5fe44ffaf0c854ad6cf7ea8f3a2d45`
  (idêntico ao P6.7/P6.8; nenhum código do driver mudou nesta parte do
  P6.9).
- Shaders `gfx/triangle.vert.spv`/`triangle.frag.spv`, alvo RGBA8 64×64,
  mesma geometria de P6.6-P6.8.

## Parte A: eixo D da matriz de vida útil — contexto novo, mesmo processo

### Por que este eixo faltava

A "matriz de vida útil" do P6.8 (`RESULTS.md` §"Matriz de vida útil")
testou processo novo, CB novo/mesmo device, e CB reenviado/mesmo device —
sempre com o **mesmo VkDevice** (logo o **mesmo contexto de kernel**,
`ctx_id=1` fixo) dentro de cada processo. A seção final do P6.8 registrou
isso explicitamente: *"Contexto Vulkan recriado dentro do mesmo processo
ainda não foi isolado: fresh-process recria contexto e processo
simultaneamente"* — classificado **ANALYZED, NÃO FECHADA**, e listado como
o primeiro item de "próximo passo útil".

### Ferramenta nova

[`quasar/tools/vk-triangle-context-matrix.c`](../../../../quasar/tools/vk-triangle-context-matrix.c)
(binário `gfx/vktri-ctxmatrix`, compilado com
`aarch64-linux-android34-clang` do NDK r29, sem warnings). Em vez de alterar
`vk-triangle-offscreen.c` — que ancora as verificações de regressão P6.3/
P6.5/P6.6 e uma dúzia de outros modos de diagnóstico, todos compartilhando
um único `VkDevice` criado uma vez em `main()` — este é um binário novo e
independente: carrega o ICD e cria **um único `VkInstance`** (mantido vivo
o processo inteiro), então repete N vezes, dentro do **mesmo processo**:
`vkCreateDevice` → triângulo completo (buffers, imagem, render pass,
pipeline, CB, draw, cópia, leitura) → `vkDestroyDevice` completo antes da
próxima iteração. Mesma geometria, formato e shaders do harness principal,
para que a distribuição de `fs_invocations` seja diretamente comparável às
baselines P6.7/P6.8 (1152 bom; 186/206/312/0 ruim).

Confirmado no código-fonte real do RADV (não por suposição) que cada
`vkCreateDevice` obtém um contexto de kernel genuinamente novo:
`radv_device.c:1599` chama `device->ws->ctx_create(...)` para cada
prioridade de fila usada; como `device->hw_ctx[priority]` começa `NULL` em
todo `radv_device` recém-alocado (`radv_device.c:1596-1597` só pula a
criação se já houver um contexto no *mesmo* struct), a chamada nunca é
pulada entre `VkDevice`s distintos. Isso resolve para
`radv_amdgpu_ctx_create` (`radv_amdgpu_cs.c:1592`) →
`ac_drm_cs_ctx_create2` (`ac_linux_drm.c:299`), que emite
`AMDGPU_CTX_OP_ALLOC_CTX` (`ac_linux_drm.c:321`) — um ioctl real de alocação
de contexto no kernel amdgpu/sgpu.

### Resultado

Controle stock primeiro, para validar a ferramenta nova antes de confiar em
qualquer resultado Quasar:

| Run | Stock `fs_invocations` (10 iterações, mesmo processo, `VkDevice` novo a cada uma) |
| --- | --- |
| 01 | 1152,1152,1152,1152,1152,1152,1152,1152,1152,1152 — **10/10 PASS** |

Stock determinístico, idêntico ao padrão já conhecido de todo P6.6-P6.8.
Confirma que a ferramenta nova está correta: criar e destruir 10 `VkDevice`s
seguidos no mesmo processo não introduz, por si, nenhum problema.

Quasar, dois lotes independentes de 10:

| Lote | `fs_invocations` por iteração | PASS |
| --- | --- | --- |
| 01 | 186,186,206,206,206,206,206,206,206,206 | 0/10 |
| 02 | 186,186,186,186,186,186,186,186,186,186 | 0/10 |

`guard_violations=0` e `status_word=0x12345678` (o CB realmente executou)
em todas as 20 iterações; `red_pixels`/`black_pixels` batem exatamente com
o par já conhecido (206↔752/2160, 186↔688/1584) — nenhum valor novo ou
anômalo apareceu. Nenhum hang, nenhuma queda de processo, em 30
criações/destruições de `VkDevice` no total (20 Quasar + 10 stock) dentro
de 3 processos. Logs brutos completos:
[`raw/stock-axisD-batch01.log`](raw/stock-axisD-batch01.log),
[`raw/quasar-axisD-batch01.log`](raw/quasar-axisD-batch01.log),
[`raw/quasar-axisD-batch02.log`](raw/quasar-axisD-batch02.log).

### Interpretação

**Rejeitado**: contexto de kernel residual dentro do processo como
explicação isolada da variabilidade. Um `VkDevice`/`ctx_id` genuinamente
novo (confirmado por citação de código, não suposição) produz exatamente a
mesma assinatura 186/206 já vista em processo novo (P6.7/P6.8), CB novo
mesmo device (P6.8) e CB reenviado mesmo device/contexto (P6.8). Isso fecha
o item que P6.8 deixou como "próximo passo útil" nº 2 com uma resposta
negativa direta, não apenas com "não testado". Não prova a causa raiz — só
elimina mais uma hipótese candidata do espaço de busca.

## Parte B: identificação dos dois BOs que P6.8 encontrou variando

### O que P6.8 tinha

`analysis/bo-equivalence.tsv` do P6.8 (10 processos capturados,
`raw/bos/q-01`…`q-10`) mostrou 13 BOs pré-submit byte-idênticos em 10/10 e
exatamente 2 entradas `DIFFERENT`:
`unmap-0005-bo-0007-0xffff800100110000.bin` e
`unmap-0006-bo-0006-0xffff800100100000.bin`. O `RESULTS.md` do P6.8 registra
a existência dessas duas entradas mas não as identifica por papel/objeto
Vulkan.

### Método de identificação

Cruzamento de três fontes independentes por execução (`q-01-events.txt`,
byte-size exato, e o código-fonte de `vk-triangle-offscreen.c` que gerou o
run capturado), não suposição:

| Handle GEM | VA | Tamanho GEM | Momento da captura | Objeto Vulkan (evidência) |
| --- | --- | --- | --- | --- |
| 6 | `0x100100000` | `0x5000` (20480B) | pré-submit (`unmap-0004`, IDENTICAL) **e** pós-submit (`unmap-0006`, DIFFERENT) | `readback_mem` — `readback_bytes = pixel_bytes(0x4000) + 2×GUARD_BYTES(256) = 0x4200`; arredondado à granularidade de página do kernel (4096B) para `0x5000`. Confirma `vk-triangle-offscreen.c:204,422,437` |
| 7 | `0x100110000` | `0x4000` (16384B) | **só** pós-submit (`unmap-0005`, DIFFERENT), nenhuma captura pré-submit no evento log | `image_mem` — imagem linear 64×64 RGBA8 empacotada sem padding de linha (`rowPitch=256`), `req.size=pixel_bytes` exato. Confirma `vk-triangle-offscreen.c:203,460,488`; o mapeamento único pós-`vkQueueWaitIdle` bate com o modo `linear_image` adicionado no P6.6 (`vkMapMemory(dev, image_mem, ...)` após o draw, usado para `image_snapshot`) |

Tabela completa dos 15 BOs vistos no trace (13 IDENTICAL + os 2 acima),
classificados pela taxonomia do P6.9 usando tamanho/ordem/VA como evidência
(handles reaproveitados pelo kernel são distinguidos por VA, não só por
número de handle):

| Papel (tamanho, VA) | Classificação | Evidência |
| --- | --- | --- |
| `vb_mem` (0x1000, `0x100000000`) | OTHER (entrada do app) | 1 página, único mapeamento pré-submit; `vertices_tri`=24B arredondado a página |
| pool de meta-shaders RADV (0xd4000=868352B, `0x100010000`) | SHADER | maior BO, escrito uma vez, nunca remapeado; tamanho compatível com o conjunto de meta-pipelines internos que `radv_device_init_meta()` compila no `vkCreateDevice` |
| preâmbulo indireto (0x1340=4928B, `0x100001000`) | COMMAND | já identificado no P6.8 (mesmo SHA-256 em 10/10) |
| 5× buffers de compilação (0x14000=81920B cada, VAs `0xe4000/0x114000/0x128000/0x13c000/0x150000`) | SHADER | mesmo tamanho exato, passo de VA constante (0x14000); um deles reusa o offset físico de mmap do kernel liberado por outro — família de buffers de compilação por estágio/passe |
| 2× região VA especial (0x40000 e 0x4000, `0xffff800000000000`/`…40000`) | SCRATCH / GART-VM | única família fora da faixa de VA `0x1000xxxxx`; padrão de alocação única no `vkCreateDevice`, nunca remapeada |
| BO pequeno (0xe4=228B, `0x100003000`) | CONTEXT | criado logo após o preâmbulo, nunca remapeado |
| BO pequeno (0x1000=4096B, `0x1000f0000`) | CONTEXT | um mapeamento pré-submit, nunca remapeado |
| **`readback_mem`** (0x5000, `0x100100000`) | **OUTPUT — varia** | ver acima |
| **`image_mem`** (0x4000, `0x100110000`) | **OUTPUT — varia** | ver acima |

### Interpretação

**Não há BO de metadado oculto e desconhecido.** As duas únicas entradas
que P6.8 encontrou variando são exatamente os dois buffers que existem
*para* conter o resultado do render — sua variação de conteúdo é a própria
`fs_invocations`/`red_pixels` já medida, reafirmada em outro nível de
observação, não uma pista causal nova. Todo BO de contexto, preâmbulo,
shader e scratch capturado pelo interposer do P6.8 continua **provado
byte-idêntico** em 10/10 execuções. Isso fecha a hipótese "existe uma BO de
metadata/tile-bin ainda não observada que o interposer já capturou mas
ninguém identificou" com uma resposta negativa: se essa BO existe, ela não
está entre as 15 que o `bo_list` do kernel referencia nesta submissão — ou
o kernel a gerencia fora do que o interposer intercepta (comando implícito,
registrador interno, FIFO de binning/rasterizador), que é exatamente a
superfície que P6.8 já tinha marcado como não alcançável com essa
instrumentação.

## O que isso NÃO prova

Nem a Parte A nem a Parte B encontram a causa raiz. Eliminam,
respectivamente: (A) contexto de kernel residual dentro do processo, e (B)
uma BO de metadata não identificada dentro do `bo_list` capturado. As
superfícies que restam genuinamente não testadas — primitive-export real
antes do rasterizador, comandos implícitos que o kernel adicione fora do
`bo_list`/IB observado, estado interno de binning/tile/cache do silício, e
a compatibilidade de regressão P5.2 no ICD gráfico (não no ICD de compute
isolado) — continuam exatamente como o P6.8 as deixou.

## Regressão

Nenhum código do ICD mudou nesta parte (`icd_fbflush.so`, mesmo SHA-256 do
P6.7/P6.8). `copy_mismatch`-equivalente (`guard_violations=0`,
`status_word` correto) preservado em todas as 30 iterações novas. Nenhuma
das restrições da seção 15 do P6.9 (`EMIT_MEM_SYNC`, guard-band,
`RELEASE_MEM`+`ACQUIRE_MEM`, `VGT_SHADER_STAGES_EN`, timing hacks) foi
repetida.

## Reproduzir

```sh
cd /data/local/tmp/quasar-p65-20260923
./gfx/vktri-ctxmatrix system gfx/triangle.vert.spv gfx/triangle.frag.spv 10
./gfx/vktri-ctxmatrix ./icd_fbflush.so gfx/triangle.vert.spv gfx/triangle.frag.spv 10
```
