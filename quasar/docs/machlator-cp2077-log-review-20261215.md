# Cyberpunk 2077 no Machlator — análise dos logs de 15/12/2026

## Atualização com Quasar carregado

Os logs `084822` e `084906` identificam `custom:vulkan.quasar.so`, Quasar
Xclipse 940. O caminho do launcher contém `Quasar_RADV_v0.4.9X`; a string
Vulkan não distingue X de Y, então a versão efetiva exige conferir o binário.
Ambos registram erros do Machlator para `args-ring`, `null-guard` e
`texture-buffer-table` em endereços `0xffff8001…`, acima do limite
`0x10000000000` do guard do tradutor. O Machlator informa que as leituras
serão zeradas e sugere revisar `kWildAddrLimit` em `air_lower.hpp`.
O log 084906 continua apresentando frames e uploads, sem aviso de GPU hang
no trecho coletado. Isso não confirma que a imagem foi renderizada corretamente.

Os endereços altos são compatíveis com a política de VA alta usada pelo
winsys RADV. O contrato de endereços de 32 bits depende do high32 do dispositivo
em caminhos específicos. Alterar a política global pode afetar esses caminhos.
Uma comparação com o guard do tradutor corrigido é a primeira opção. Uma
política de VA baixa para alocações elegíveis exigiria testes no aparelho.
Nenhuma correção de driver foi validada para esta tela preta.

## Candidato v0.4.9Z Cyber Test

O ZIP `dist/RADV_QUASAR_v0.4.9Z_CYBER_TEST.zip` foi compilado para Android
ARM64. Para a Xclipse 940, o winsys tenta o gerenciador de VA baixo em
alocações sem requisito de janela de 32 bits ou capture/replay. Se ele falhar,
o winsys tenta o gerenciador anterior. A política das demais GPUs permanece
igual. `QUASAR_LOW_VA=0` ou `debug.quasar_low_va=0` desativa a preferência.

O objetivo é verificar se o Machlator deixa de rejeitar os buffers pelo
limite do guard. O candidato ainda precisa de teste no aparelho. Alocações
de 32 bits continuam usando a janela exigida pelo hardware e podem continuar
acima do limite do Machlator. Para confirmar o resultado, confira o log de
início, os erros `shader pointer guard limit` e a imagem da introdução.
O ZIP Y permanece disponível para comparação.

## Retorno do teste

O usuário informou que o Cyberpunk passou a funcionar após o candidato Z.
Ainda não foi recebido um log dessa execução para confirmar a política de VA
efetivamente usada, o desaparecimento dos erros do guard ou a estabilidade em
partidas mais longas. A compatibilidade com outros jogos segue em aberto.

## Identificação da sessão

O ZIP contém nove logs. Todos registram `Vulkan driver: system` e selecionam
`Samsung Xclipse 940`. A sessão `machlator_20261215_080433.log` identifica
`Samsung Proprietary driver`, SPAL 25.3.3, hash `9d9e5e5dc2`, no SM-S926B.
Não há identificação do Quasar Y nessa sessão. A opção do launcher e a
biblioteca efetivamente carregada precisam ser verificadas em uma nova execução.

## Sinais da sessão 080433

* Na inicialização, o Machlator relata `maxPushConstantsSize 128 < 232 bytes`
  e avisa que shaders podem ler endereços incorretos. O próprio diagnóstico
  indica reduzir `kPcInlineBufs`. Na árvore atual do RADV, o limite anunciado
  é `MAX_PUSH_CONSTANTS_SIZE`, definido como 256. O limite do driver deve ser
  respeitado pelo tradutor em cada execução.
* Às 08:05:44, `vkCreateComputePipelines` falha com `-1` no decodificador BC.
  O log informa que as texturas BC ficam vazias. Isso é relevante para as
  imagens magenta, embora a origem da falha da criação não esteja registrada.
* Às 08:08:42, aparecem erros de `functionHandleWithFunction` no caminho de
  ray tracing. Os handles relatados são zero. Não há prova de que sejam a
  causa do travamento posterior.
* Às 08:10:16, o Machlator avisa que o command buffer 123521 está em execução
  há mais de cinco segundos. São 29 avisos desse tipo até o fim do arquivo.
  O log diz que os GPU breadcrumbs estavam desligados. Não há um relatório
  de unidade faulting ou uma causa conclusiva para o bloqueio.
* O `StagingCheck` registra uploads sem alterações detectadas durante a espera
  ou entre encode e commit. Isso não valida o conteúdo decodificado nem os
  render targets. As métricas de memória registram folga, mas não excluem
  uma falha de alocação específica.

## Próxima reprodução

Selecionar o Quasar Y no Machlator e conferir no início do novo log a linha
`Driver [...]` e o nome do dispositivo. Se continuar indicando Samsung
Proprietary/SPAL, verificar a seleção e o carregamento do ICD antes de comparar
resultados com o Y. Ativar **Debug → GPU breadcrumbs** e repetir o mesmo
percurso para obter o pass ou dispatch associado ao bloqueio. Se disponível,
comparar uma execução com ray tracing desligado, mantendo as demais opções.
Preservar o log completo de cada execução.

Esta análise não atribui os erros ao Quasar Y e não valida uma correção nele.
