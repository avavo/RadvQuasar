# 0.2.3 — glitch visual do Cuphead

**Estado vigente, 06/10:** build ativa
[perf-restored](../../../packages/quasar940-adrenotools/perf-restored/README.md),
0001–0029 + 0033–0039: desempenho recolocado e BCn/ASTC 0030–0032 retirados.
0024/ID e 0039/nome preservados. Usuário relatou solução; screenshot do título
limpo e pacote em maps confirmados. Validar outros cenários antes de PASS amplo;
culpado individual entre os patches retirados ainda não isolado.
Rollback29 falhou por relato e retirava 0039, reabrindo a seleção conhecida.
Addons upload/draw continuam retirados; capturas abaixo são histórico.

**Continuação 2026-10-06:** o resultado de 03/10 permanece válido no escopo
visual5/Ludashi, mas Cuphead/perf6 no Winlator vanilla voltou a corromper.
A camada instalada nesse launcher seleciona BC1–BC3 pelo **nome Xclipse**,
não pelo driverID; forçar Samsung não resolveu. 0039/perf6-r2 acrescenta a
identidade real de hardware, preservando 0024 e os fixes GPU. Reproducer
BC3/core wrong=16384→0; 24 pares BC1–BC3 exatos Samsung. **Cuphead/r2 foi
testado e ainda falha visualmente**, apesar de BC3 nativo confirmado no log.
[Evidência vigente](../../../data/devices/SM-S926B/2026-10-06-cuphead-name-35/RESULTS.md).
Os controles BC3/A8 nas dimensões reais passam; a investigação registrou
[bytes de upload do próprio jogo](../../../data/devices/SM-S926B/2026-10-06-cuphead-upload-36/RESULTS.md).
Não reinterpretar o resultado histórico como PASS do perf6/vanilla.

Atualizado em 2026-10-04; conclusão da investigação em 2026-10-03.
Estado: **causa PROVEN; corrigido no driver** (visual5 = 0022 +
0023 + 0024) e validado no Cuphead com o Ludashi de fábrica.
[Causa, evidência e correção](../../../data/devices/SM-S926B/2026-10-03-cuphead-bcn-layer-14/RESULTS.md).
Esta milestone é exclusiva do Cuphead. Não inclui diag7, outros jogos nem uma
nova investigação geral de DEVICE_LOST. A proposta de patch **0023** de hang
é diferente da milestone **0.2.3**: foi testada no Cuphead dentro do visual5,
mas permanece fora da lista consolidada 0001–0022. A etapa atual é
[0.2.5 / geom2](../../../data/devices/SM-S926B/2026-10-04-geometry-0025-closure-16/RESULTS.md),
ainda sem teste local em jogos nesta rodada; não transferir automaticamente a validação do visual5.

## Resultado (2026-10-03)

A `VK_LAYER_BCN_BCnLayer` instalada no Ludashi (build equivalente a
leegao/bcn_layer `9236231`) emula BC1–BC3 em todo driver que não seja o Samsung
proprietário, mas só intercepta o `vkCmdCopyBufferToImage` antigo. O DXVK 2.x
envia texturas com `vkCmdCopyBufferToImage2`, que passa direto: os blocos BC3
crus caem na imagem RGBA8 substituta. O resultado são listras coloridas e a
imagem lavada. O DXVK 1.10.3 usa a função antiga, e o stock mantém BC3 nativo;
por isso os dois controles abriam corretos.

O A/B nativo com o controle `9236231` e com o fix upstream `20a3411`, mesmo
toolchain, isola o commit: o upload `core` vai de 16384/16384 pixels errados a
0. A camada `20a3411` foi instalada no Ludashi, com backup do original, e o
Cuphead ficou correto no menu, no loading e no gameplay. O driver Quasar não
mudou. Aliases `KHR` e outros jogos ficam registrados para 0.2.4.

Trocar a camada não persiste: recriar o container reextrai a camada antiga. A correção
distribuível está no driver. A camada e o Wrapper decidem BCn só pelo driverID, então o
[0024](../../../quasar/radv-integration/mesa-26.3-devel/wrapper-driver-id-20261003/README.md)
faz o 940 reportar o ID Samsung sob o Wrapper. Com isso, BC1–BC3 seguem nativos e
idênticos ao stock bit a bit, sem editar o launcher. Cuphead correto com o visual5 no
container recriado.

O histórico abaixo é preservado como foi escrito durante a investigação.

## Fontes e limites deste registro

Este documento consolida a sessão recente trazida pelo usuário na conversa,
o código local do probe A8, os metadados `visual1` e a instrumentação existente
na árvore externa de Mesa. As capturas e logs completos daquela sessão ainda
não estão publicados em `data/devices/`. As medições narradas abaixo são
**resultados reportados**, não uma nova verificação dos pixels/logs nesta rodada.
Não se inventaram dumps, draws culpados, resultados de A/B ou regressões.

Para evidência anterior diretamente versionada, consultar os
[testes de layout/0021](../../../data/devices/SM-S926B/2026-10-02-visual-delay-10/RESULTS.md)
e o [controle diag6](../../../data/devices/SM-S926B/2026-10-02-gpu-report-12/RESULTS.md).

## Sintoma e comparação visual

Corrupção persistente desde o início, observada em menu, loading, gameplay,
transições, efeitos, HUD, personagens, background e partículas. A cena ainda
é reconhecível, com imagem lavada/escurecida, tom oliva e ruído com listras
verticais. Tratar como corrupção generalizada até localizar a etapa causadora.

A sessão relatou cinco screenshots Quasar e cinco stock. O primeiro conjunto
comparava telas diferentes do menu; houve depois captura na mesma seleção de
save. A análise inicial de regiões reportou a aproximação
`Quasar ≈ 0,30 × stock + (79,80,55)`, erro até quatro níveis de cor, e cerca
de 55% do ruído Quasar constante ao longo das colunas, contra até 10% no stock.
Esses números não constituem uma comparação pixel a pixel revalidada aqui.
Uma camada de filme/granulado de tela cheia é **LIKELY como hipótese visual**,
não identificação de shader, textura ou draw. Não limitar a investigação a ela.

## Linha do tempo da sessão relatada

1. O usuário já testou Ludashi com opções do Wrapper iguais às usadas no
   GameNative: o visual não melhorou. Não repetir esse A/B como pendência.
2. Capturas e logs mostraram uma abertura visualmente correta com Quasar e
   DXVK **1.10.3-async**, e corrupção com **2.7.1-gplasync**. O stock falhou
   ao iniciar 2.7.1 por `maintenance5`; isso **não** era um controle stock
   positivo no mesmo DXVK. As sessões 1.10.3 encerraram com falhas de submit/
   fences, registradas separadamente do objetivo visual.
3. Foi autorizado e criado `dxvk.conf` na pasta do Cuphead com
   `dxvk.enableDescriptorBuffer = False`. A sessão observou que `DXVKCONFIG`
   não era o nome lido; não tratar isso como prova de opção efetiva por si só.
4. Novo controle: **stock e Quasar com DXVK 2.3-gplasync**, mesma tela de
   título. Stock correto, Quasar corrompido. Os logs reportados não mostraram
   descriptor buffer em nenhum dos dois; a opção acima não existia nessa
   versão. Descriptor buffer não é causa **necessária** desse controle.
5. `dxvk.conf` foi trocado para `dxvk.enableGraphicsPipelineLibrary = False`.
   Cuphead Quasar reaberto: corrupção persistiu. GPL desligado não resolveu.
6. Investigado `VK_FORMAT_A8_UNORM_KHR`, motivado pelo caminho maintenance5.
   Criados [probe Vulkan](../../../quasar/tools/vk-a8-probe.c) e
   [shader padrão](../../../quasar/tests/graphics/scenes/a8pat.frag).
   Relatadas 36 operações nativas A8 corretas; um erro do controle R8 foi
   atribuído a arredondamento do oracle. O código está preservado, mas logs
   completos e validação final do oracle R8 continuam sem registro público.
7. Propriedade `debug.mesa.radv.debug = img,nodcc` ativada para imagens e
   controle DCC. Corrupção persistiu. Entre 290 imagens reportadas, nenhuma
   A8; havia RGBA8, R8, depth e R16. 73 texturas R8 grandes foram descritas
   como scanout. Isso é uma pista de layout, **não prova de tiling incorreto**.
8. `nodcc` foi retirado; teste ACO conservador, sem otimizações/reordenação
   e com esperas de memória forçadas, também não resolveu. A conversa não
   preservou a lista exata das quatro flags nem sua confirmação no log.
9. Desenvolvido **visual1**, sobre 0022 + diag6, para listar fragment shaders,
   omitir grupos de draws e solicitar dumps. Compilação concluída na sessão;
   a rodada interrompeu enquanto anunciava o empacotamento.
10. Na conferência local de 2026-10-03 o ZIP completo foi localizado em
    Downloads e no diretório temporário de empacotamento. Isso confirma a
    existência do pacote, **não envio, seleção no launcher ou execução no jogo**.

## Hipóteses: o que mudou e o que continua aberto

| Hipótese/afirmação | Classe | Evidência e limite |
| --- | --- | --- |
| Corrupção em Quasar/2.3 e stock correto no mesmo DXVK | SUPPORTED | Screenshots e logs descritos na sessão; dados recentes ainda não publicados |
| Igualar resource type/cache do Wrapper basta para resolver | REFUTED | Usuário testou e o sintoma permaneceu; não elimina qualquer interação do Wrapper |
| Descriptor buffer é necessário para o glitch | REFUTED | Controle 2.3 reproduz sem esse caminho; não prova que todo descriptor esteja correto |
| Desligar GPL basta para resolver | REFUTED | Reabertura sem GPL continuou corrompida; não elimina prologs compartilhados ou outro estado |
| Desligar DCC basta para resolver | REFUTED | A/B `nodcc` relatado sem melhora; não valida todos os layouts/compressões |
| Uso de imagem A8 causa esse lançamento | REFUTED no inventário reportado | Nenhuma A8 entre as imagens listadas; testes básicos não cobrem todo uso possível |
| ACO conservador resolve | REFUTED no teste reportado | Sem melhora; não descarta toda tradução/ISA, nem identifica qual flag foi efetiva |
| Camada fullscreen de filme/granulado | REFUTED como causa | O granulado é do jogo; a textura corrompida era BC3 crua lida como RGBA8 |
| R8/scanout é layout errado | OPEN | Contagem de imagens não prova relação causal |
| Draw, shader, sampler, descriptor ou estágio culpado | RESOLVIDO | Upload BCn via `vkCmdCopyBufferToImage2` sem interceptação na camada BCn; ver resultado acima |
| Glitch eliminado por correção | PROVEN | Camada `20a3411` no Ludashi; A/B nativo 9236231 × 20a3411 e validação no jogo |

**PROVEN** fica reservado a evidência causal verificável no cenário delimitado.
**SUPPORTED** significa observações consistentes; **LIKELY**, hipótese plausível;
**OPEN**, sem conclusão; **REFUTED**, hipótese específica contrariada pelo teste,
sem absolver o componente inteiro. O uso anterior de “todas as categorias
descartadas” foi amplo demais e não é adotado neste registro.

## Instrumentação visual1 preservada

Os [metadados e limites do pacote](../../../packages/quasar940-adrenotools/visual1/README.md)
documentam o ZIP existente. O código Mesa estava na árvore externa temporária,
não na série de produção versionada; sua preservação reproduzível é registrada
no [addon visual1](../../../quasar/radv-integration/mesa-26.3-devel/cuphead-visual1-20261003/README.md).

O identificador `ps` usa oito bytes do hash do fragment shader. Assim, um
controle omite **todos os draws com esse shader**, não um draw único ou
necessariamente um único pipeline. Ausência de artefato após omitir um grupo
localiza um candidato; não é uma correção e não prova causa raiz. `invert 1`
pode deixar de produzir recursos intermediários necessários ao frame.

O controle é relido durante **gravação** de comandos, não modifica command
buffers já gravados/reutilizados. Os arquivos de controle precisam ter
mtime/tamanho atualizado e `QV_CTL` confirmado. A instrumentação mantém
SPIR-V/NIR/ACO quando disponível; `.asm` não garante disassembly do binário.
Dados extraídos do jogo permanecem privados até revisão.

## Histórico: estado intermediário antes do fechamento

Durante a bisseção, houve `dxvk.conf` com GPL desabilitado e propriedades de
debug/compilação. Esse era o estado intermediário, não uma instrução atual
para repetir o A/B. O fechamento posterior registrou Cuphead correto com
visual5 e container recriado; conferir as seções de resultado acima.
Esta atualização documental não altera configurações do aparelho.

## Histórico: plano executado durante a retomada

### Retomada ao vivo em 2026-10-03

O visual1 foi efetivamente confirmado no processo e o glitch reproduzido.
Sete grupos ativos foram omitidos individualmente, com confirmação no logger
e dumps de42 arquivos. O corte `20ff…` congela a imagem: duas capturas
separadas por três segundos foram idênticas na região do jogo analisada.
Portanto, seu glitch persistente **não** refuta esse passe. Omissões restantes
também podem quebrar intermediários; nenhum draw foi declarado culpado.

Foi compilado e enviado **visual2**, que adiciona estado CPU/descriptors e
binário shader sem alterar a renderização. À época aguardava reabertura;
depois visual2/3/4 capturaram estado, constantes e a textura BC3 corrompida.
O controle de omissão foi neutralizado.
[Evidência e limites](../../../data/devices/SM-S926B/2026-10-03-cuphead-visual-13/RESULTS.md).

Os itens abaixo eram o plano antes dessa retomada; não são pendências atuais
da 0.2.3. A causa e a correção foram estabelecidas no resultado de fechamento.

1. Validar logger/controle visual1 sem omissão, mantendo o Cuphead reproduzível.
2. Isolar grupos de shaders/draws com o menor A/B; registrar mudança visual e
   efeitos colaterais. Não transformar draw skip em workaround de entrega.
3. Correlacionar shader/estado/recurso candidato com dumps e um reproducer
   mínimo. Só implementar quando houver evidência suficiente da causa.
4. Validar menu, loading, gameplay, transições, efeitos, HUD, personagens,
   background e partículas, mais regressões fundamentais do caminho alterado.

O estado OPEN descrito na retomada foi superado pelo fechamento do visual5.
Não se transfere esse resultado para todos os jogos nem para geom1/geom2.
