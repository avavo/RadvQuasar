# RDR2 / Vulkan — revisão estática antes do teste local

2026-10-04. Escopo: revisar o caminho esperado e cruzá-lo com os defeitos GFX
já comprovados no port. **Não houve execução local do RDR2 nem correção
específica para ele. Causa do `ERR_GFX_STATE`: OPEN.**

## O que sabemos

- Relato externo, repassado pelo usuário: RDR2 em **Vulkan**, em outro
  aparelho, falhou com `ERR_GFX_STATE` no geom1 e no geom2. Geom2 durou mais.
- Modelo do aparelho, cenário, duração e logs causais não disponíveis.
  Não atribuir esse relato ao S926B conectado nem aos seus contadores.
- Maior duração não prova que o alinhamento LDS resolveu parte desse erro:
  não há repetição controlada nem registro dos shaders usados pelo jogo.
- O usuário pretende baixar o jogo para um teste local posterior. Esta
  revisão não depende de conseguir logs do colaborador.

`ERR_GFX_STATE` é a mensagem da aplicação, não um código `VkResult`, um
registrador AMD ou uma indicação do `gfx_level` correto. O nome coloca
gráficos como prioridade de investigação, mas não distingue compilação,
estado de pipeline, memória, submit/sincronização ou apresentação.
A [página oficial da Rockstar](https://support.rockstargames.com/articles/7n3mPnDq5ld6M6KIXboneC/red-dead-redemption-2-on-pc-crashing-with-err-gfx-state-error)
também trata esse erro com diferentes medidas de diagnóstico; não atribui
uma causa única. Suas instruções para Windows de desktop não constituem
um fix do Quasar/Winlator.

## Caminho esperado

```text
RDR2.exe, renderizador Vulkan
  → vulkan-1 / winevulkan (ABI Windows, handles e superfícies)
  → driver gráfico do Wine / loader Vulkan do host
  → Wrapper + camadas do launcher / carregamento por adrenotools
  → ICD Quasar (RADV modificado)
      SPIR-V → NIR → ACO → ISA Xclipse
      command buffers → PM4 → winsys → kernel sgpu → GPU
  → acquire/present e swapchain do Wrapper → composição Android
```

Isso descreve a arquitetura esperada, não uma captura do aparelho externo.
O [código primário do Wine](https://github.com/wine-mirror/wine/blob/master/dlls/winevulkan/vulkan.c)
mostra a obtenção do driver Vulkan e o encaminhamento de criação de instância
e comandos ao host. O master consultado é referência arquitetural, não a
versão certificada do Wine do teste externo.

**Não passa por DXVK/vkd3d para traduzir o renderizador Vulkan.** Desligar GPL
em `dxvk.conf` não diagnostica esse caminho. Graphics usa ACO, não o encoder
XIR próprio. Compute também usa ACO por padrão; `RADV_QUASAR_INSTALL` é
opt-in, limitado e fail-closed (`radv_pipeline_compute.c`). Não ativá-lo
globalmente para tentar consertar um jogo.

## Cruzamento com os bugs GFX já encontrados

O 940 não pode ser tratado globalmente como uma geração AMD única:
`gfx_level` continua GFX10_3; `gfx11_shader_core`/`desc_gfx_level` selecionam
ISA e descritores GFX11; `gfx11_ge` seleciona caminhos de geometria do 940.
Essa separação é relevante para todos os estágios abaixo.

| Prioridade de revisão | Defeito comprovado no port / caminho atual | Situação para RDR2 |
| --- | --- | --- |
| GE, GS, tessellation e rings | [0025](../../../quasar/radv-integration/mesa-26.3-devel/geometry-ngg-only-20261004/README.md): NGG, wave32, ponteiros HS/GS, XFB e queries; geom2 alinha a base LDS a 8 B | **OPEN**: não sabemos se o jogo usa os casos corrigidos ou outra combinação |
| ISA e hazards de shaders | [0020](../../../quasar/radv-integration/mesa-26.3-devel/vopd-capability-20261002/README.md) impede VOPD não suportado; [0021](../../../quasar/radv-integration/mesa-26.3-devel/delay-capability-20261002/README.md) respeita `no_delay_alu` | **PROVEN nas sondas**, não cobertura de todos os shaders do jogo |
| Vertex input/prolog e pipeline state | [0022](../../../quasar/radv-integration/mesa-26.3-devel/vertex-prolog-desc-20261002/README.md) usa formatos do descriptor level correto | Regressões preservadas; estados/draws do RDR2 **NOT TESTED** |
| Barriers, partial flush, RELEASE_MEM e submit | [0023](../../../quasar/radv-integration/mesa-26.3-devel/fix-hang-940-20261003/README.md) aplica partial flush por draw/dispatch no 940 | Workaround validado em janelas de outros jogos; estabilidade do RDR2 **OPEN** |
| Texturas, imports e endereços | [0018](../../../quasar/radv-integration/mesa-26.3-devel/gta-import-va32-20261001/README.md) corrige VA32 importado; [0024](../../../quasar/radv-integration/mesa-26.3-devel/wrapper-driver-id-20261003/README.md) preserva BC1–BC3 nativos sob Wrapper | Esses fixes não cobrem toda memória ou todos os formatos |

Todos estão na composição do geom2. A precedência acima é uma **prioridade
de auditoria baseada no histórico**, não probabilidade causal comprovada.
Não confundir GFX (pipeline inteiro/ring) com GE (geometry engine).

O alinhamento novo tem causa **PROVEN nos dois reproducers nativos**:
uma leitura LDS de 64 bits declarada alinhada a 8 recebia bases 1700/60 B.
Padding de 4 B corrigiu dados/índices. Não há evidência para chamar isso de
causa do RDR2. `RADV_XCLIPSE_GE_WAVE64=1` não é solução: GS rasterizando
pode voltar a travar nesse modo. Trocar todo `gfx_level` para GFX11 também
alteraria PM4, memória, formatos e outros blocos ainda híbridos.

## Outras fronteiras revisadas

**Capabilities / negociação — medido, não promessa geral.** Vulkan
**1.4.363** no dispositivo geom2, direto e via Wrapper Ludashi. A lista muda
de **223** extensões no ICD para **209** no Wrapper, com remoção de 23 e
adição de 9. WSI/swapchain de desktop aparecem pelo Wrapper, não pelo ICD
Android direto. O Wine ainda é outra fronteira de conversão/filtragem.
[Listas medidas](../../../data/devices/SM-S926B/2026-10-04-geometry-0025-closure-16/RESULTS.md).
O requisito do usuário de 227 permanece **OPEN**. Não sabemos a lista de
extensões/features efetivamente pedida pelo RDR2, e contagem não substitui
suporte às features, formatos, limites e entrypoints solicitados.

**Memória / streaming — OPEN para carga prolongada.** O port usa UMA/GTT e
expõe tipos device-local/host-visible; import externo tem restrições próprias.
VA de 32 bits de um BO não implica jogo de 32 bits: mesmo uma aplicação x64
pode usar esses recursos. Testes pequenos de BO/import/readback não provam
residência, lifetime, budget ou reclaim durante streaming pesado. Não há
evidência de OOM, reclaim ou page fault do RDR2; não aumentar heaps/limites
anunciados ou remover guardas para tentar encobrir a mensagem.

**Shaders e features menos cobertas — NOT TESTED.** As sondas 0025 cobrem
GS/TES específicos, não todas as topologias, streams, instâncias, atomics,
subgroups e trocas de pipeline. Extensões de ray tracing constam da lista
medida, mas não foram validadas nesta rodada; mesh/task também não. Não
presumir que o RDR2 usa qualquer uma delas sem observar a negociação/shaders.

**Queues / sincronização — SUPPORTED no código, cobertura parcial.** Há
caminhos distintos de preamble/rings, waits e submit. O winsys distingue
falha de memória (`-ENOMEM`), contexto perdido inocente (`-ECANCELED`),
soft recovery (`-ENODATA`) e hard recovery (`-ETIME`); estes três últimos
viram `VK_ERROR_DEVICE_LOST`. Isso torna importante guardar o **primeiro
erro**, não só a mensagem final. Não chamar todo erro de submit de OOM ou
todo fence externo atrasado de shader quebrado.

**Apresentação — OPEN para o cenário real.** Os testes Wrapper anteriores
comprovam apresentação no seu subconjunto, não toda combinação de acquire,
present, imagens em voo e recriação de swapchain. O wrapper participa do
caminho de sincronização e importação. Uma falha após apresentar muitos
frames não exclui esses componentes nem prova geometry engine.

## Fontes locais auditadas

Árvore `mesa263-visual5-src`, base Mesa `e1f3f372` + série/propostas até 0025;
[replay geom2: 25 patches / 109 arquivos](../../../data/devices/SM-S926B/2026-10-04-geometry-0025-closure-16/replay-geom2.json).
Principais pontos:

- `src/amd/common/ac_gpu_info.c`: identidade 940, register map e separação de ISA/descritores.
- `src/amd/vulkan/radv_physical_device.c`: features, limites, tipos de memória,
  gates de queues/mesh/RT e `gfx11_ge`.
- `radv_shader.c`, `radv_shader_info.c`, `radv_shader_args.c`,
  `radv_pipeline_graphics.c`, `nir/radv_nir_lower_abi.c`: opções ACO, layout
  LDS/SGPR e ponteiros de rings. `radv_pipeline_compute.c`: gate opt-in.
- `radv_cmd_buffer.c`, `radv_cs.c`, `radv_query.c`, `radv_queue.c`: estado,
  XFB/queries, preambles, flush e submissão.
- `winsys/amdgpu/radv_amdgpu_bo.c`, `radv_amdgpu_cs.c`: BO/VA e códigos de erro.
- `radv_wsi.h` e listas reais do loader/Wrapper: fronteira de apresentação.

Ler um branch `gfx_level >= GFX11` remanescente não prova um bug: há blocos
que devem continuar GFX10_3. Nesta revisão não identificamos uma nova
violação causal suficiente para aplicar outro patch de driver.

## Quando o jogo estiver instalado

Revisão adicional pedida pelo usuário: [BC1–BC3, 2026-10-04](../../../data/devices/SM-S926B/2026-10-04-bcn-native-review-17/RESULTS.md).
72 pares nativos idênticos ao Samsung no subconjunto testado; controle
ampliado com camada original ainda OPEN. Não estabelece a textura/formato
que o RDR2 usa no ponto de falha, não elimina outras combinações BC e não
constitui correção do `ERR_GFX_STATE`.

1. Reproduzir localmente com geom2 e Vulkan, preservando as configurações.
   Registrar se falha ao criar dispositivo/pipeline, carregar ou em gameplay.
2. Guardar o primeiro erro Wine/Vulkan/RADV, os contadores GPU antes/depois
   e memória por processo. Só ampliar a captura quando o erro apontar o estágio.
3. Se houver DEVICE_LOST/TDR, capturar o submit/draw/shader e o contexto
   relevante. Se houver OOM ou falha de pipeline/WSI, seguir esse ramo.
   Não ativar diag6 inteiro automaticamente: muda timing e serialização.
4. Fazer o menor A/B indicado pela evidência e confirmar no reproducer;
   não desligar várias features ou apagar todos os caches de uma vez.
5. Comparar stock quando ele conseguir executar a mesma API/cenário;
   depois validar a correção e as regressões do caminho alterado.

**Saída desta revisão:** caminhos e riscos priorizados/documentados;
nenhuma causa inventada. RDR2 continua **FAIL relatado / causa OPEN**.
