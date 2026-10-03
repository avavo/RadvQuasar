# 0.2.3 — glitch visual do Cuphead

Atualizado em 2026-10-03. Estado: **OPEN; nenhuma correção visual comprovada**.
Esta milestone é exclusiva do Cuphead. Não inclui diag7, outros jogos nem uma
nova investigação geral de DEVICE_LOST. A numeração da milestone **0.2.3** não
significa que a proposta de patch **0023** de hang já foi integrada ou testada
no Cuphead.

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
| Camada fullscreen de filme/granulado | LIKELY | Aparência e composição sugerem; draw/recurso ainda não identificado |
| R8/scanout é layout errado | OPEN | Contagem de imagens não prova relação causal |
| Draw, shader, sampler, descriptor ou estágio culpado | OPEN | Nenhuma bisseção visual1 registrada |
| Glitch eliminado por patch | OPEN | Não existe patch visual validado |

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

## Estado a restaurar/conferir antes do próximo A/B

A última sessão deixou `dxvk.conf` com GPL desabilitado e alterou propriedades
de debug/compilação; o estado final exato dessas flags não foi confirmado
nesta rodada. Não comparar execuções futuras sem registrar as opções efetivas
do controle e restaurar somente as alterações feitas para o experimento.
**Nenhuma configuração, cache, seleção de driver ou propriedade do aparelho
foi alterada durante esta atualização documental.**

## Próximo trabalho autorizado pela milestone, ainda não executado aqui

1. Validar logger/controle visual1 sem omissão, mantendo o Cuphead reproduzível.
2. Isolar grupos de shaders/draws com o menor A/B; registrar mudança visual e
   efeitos colaterais. Não transformar draw skip em workaround de entrega.
3. Correlacionar shader/estado/recurso candidato com dumps e um reproducer
   mínimo. Só implementar quando houver evidência suficiente da causa.
4. Validar menu, loading, gameplay, transições, efeitos, HUD, personagens,
   background e partículas, mais regressões fundamentais do caminho alterado.

Até lá: **0.2.3 OPEN**. Nenhuma conclusão de hang transferida de outro jogo,
nenhum novo teste GPU executado nesta rodada, nenhum fix visual anunciado.
