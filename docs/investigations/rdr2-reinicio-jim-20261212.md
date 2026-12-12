# RDR2: reinício e comparação com o Jim — 12/12/2026

Referência verificada: [JimVulkan/radv-xclipse `1fb017bd`](https://github.com/JimVulkan/radv-xclipse/commit/1fb017bd6fd0509b82f08463b89b53d05409b35f), ainda o HEAD de `main` na consulta. O recorte continua sendo a Xclipse 940; os caminhos exclusivos de outras GPUs ficam fora do escopo. Esta revisão não certifica equivalência integral dos 89 arquivos alterados pelo commit.

## O que se observou

Na captura da 0.4.9i, a S2MPU registrou uma tentativa de escrita de 16 bytes pela GPU em página sem permissão. A tabela e o TLB da proteção registraram permissão zero para aquela página. Cerca de cinco segundos depois o kernel registrou timeout de `gfx_0.0.0` associado ao processo `RDR2.exe`, tentou recuperar a GPU, registrou falha ao colocá-la em estado inativo (`failed to quiesce gpu`) e invocou explicitamente o watchdog (`WDTRESET right now!`). A 0.4.9h teve o mesmo padrão de escrita bloqueada e timeout; sua captura terminou durante a recuperação, antes de mostrar o watchdog.

Esses eventos sustentam uma sequência de falha de acesso, bloqueio da GPU e reinício ordenado pelo kernel após falha de recuperação. Eles **não identificam** a instrução ou o BO responsável. A proximidade de liberações de BO não demonstra que alguma tenha causado a escrita. O endereço físico da S2MPU não deve ser comparado diretamente com o endereço virtual do driver. O texto `HW defect detected` é a mensagem de diagnóstico do kernel, não prova defeito físico do aparelho. Não há nesta evidência uma confirmação de desligamento térmico.

## Diferenças relevantes ainda abertas

* Em `mesa/src/amd/vulkan/nir/radv_nir_xclipse_sampling.c`, o tratamento experimental de amostras retorna sem atuar em acessos sparse ou descritores de textura/sampler não uniformes. O Jim propaga os indicadores de não uniformidade em partes dos seus filtros; o alcance exato difere por operação e sparse também possui restrições. Não afirmar equivalência. É uma lacuna de compatibilidade e requer casos de teste próprios; não foi ligada à falha de escrita.
* A amostragem RGB96 linear do Quasar é opcional. Uma barreira global depois de escrita da CPU falhou no teste isolado; memória externa e concorrência entre filas também precisam ser verificadas. O teste RGB96 com o seletor da 0.4.9j também falhou. Não há evidência de que esse caminho opcional estivesse ativo no RDR2.
* MinLOD, min/max, filtros 3D, sombras e anisotropia têm testes pontuais aprovados, mas não uma validação completa de combinações, imagens sparse ou concorrência. O commit do Jim e a implementação adaptada não são idênticos.
* A biblioteca FP64, atômicas, queries NGG, proteção de dependência EXEC e bloqueio de prefetch CP DMA na 940 têm implementações no Quasar; isso não prova paridade em todos os casos. O Quasar bloqueia o prefetch na emissão e nos binds, embora a guarda esteja em outro lugar em relação ao Jim. A configuração padrão registrada na execução desativa o prefetch.
* Há suporte ao build ThinLTO, mas a 0.4.9i/j não possui PGO coletado no aparelho. O perfil do Jim é para outro binário e outra carga; não prova ganho nem corrige essa falha.
* A correção da 0.4.9i que mantém os preâmbulos depois de timeout não foi demonstrada como atingida e o reinício continuou. O BCnShim foi integrado depois dessas capturas e não explica retroativamente as falhas da 0.4.9h/i.

## Hipóteses a distinguir

1. Uso de uma alocação após seu tempo de vida, vínculo ou permissão de GPU terminar; outra hipótese é tradução/mapeamento incorreto, inclusive atualização tardia de tabela ou sincronização de filas. A informação atual não distingue essas possibilidades, nem estabelece se a origem está no Quasar, no kernel ou na interação entre eles.
2. Comando ou descritor incorreto, erro em shader, endereço ou tamanho calculado incorretamente. A escrita de 16 bytes torna necessário examinar o trabalho submetido, mas não identifica o componente que escreveu.
3. Falha no controle de memória protegida ou na recuperação da GPU no kernel. O log comprova a falha de recuperação; não demonstra por que a proteção rejeitou a escrita.

O [PR #6 do Jim](https://github.com/JimVulkan/radv-xclipse/pull/6) documenta travamentos na 940 associados a prefetch de shader via CP DMA e a abordagem de desativá-lo. Esse é um risco conhecido, mas o prefetch já estava desativado por padrão no teste e não explica sozinho a escrita bloqueada registrada.

## Próxima captura

Para atribuir a falha, capturar uma reprodução com o mesmo driver e perfil identificados, correlação entre mapeamentos/PTE e comandos, e, se viável, `RADV_DEBUG=hang` no processo do jogo. Essa opção serializa a execução e pode alterar a reprodução; o modo é de diagnóstico e deve ser comparado com uma execução sem ele. Guardar os logs de endereços somente localmente. Comparar o mesmo trecho com o driver de sistema e com o BCnShim desativado ajuda a delimitar a origem, sem afirmar que um teste negativo elimine uma condição intermitente. O código do Quasar usa `RADV_DEBUG` via opções Mesa; a configuração deve chegar ao processo antes de abrir o Vulkan.

O próprio [projeto JimVulkan](https://github.com/JimVulkan/radv-xclipse/releases) descreve captura `RADV_DEBUG=hang` e informa que uma GPU presa pode continuar afetando processos seguintes. A documentação do [kernel AMDGPU](https://www.kernel.org/doc/html/latest/gpu/amdgpu/debugging.html) descreve o uso de contexto de processo e descritores na investigação de falhas de GPU; suas descrições gerais não demonstram o mecanismo específico do kernel Samsung.

## Revisão posterior de residência e sincronização

O usuário informou que a 0.4.9a, com `QUASAR_RAM=1`, às vezes congelava, mas acredita que não reiniciava. É relato útil para comparação, ainda não uma reprodução controlada. O caminho de residência de host pointers já existia na 0.4.9a e o registro da 0.4.9i mostrou `submit_resident=2`; isso não demonstra que o caminho esteja envolvido na falha. Entre as mudanças posteriores à 0.4.9a estão o buffer compartilhado de queries NGG e a biblioteca FP64, além de várias rotas de imagem experimentais; não há evidência suficiente para apontar uma como responsável.

Na revisão do winsys foram encontrados problemas concretos: a lista de BOs recém-importados era descartada antes de o kernel aceitar a submissão, permitindo que uma submissão concorrente saísse sem o BO; em falta de memória podia ser descartada sem ter sido enviada; e falha ao crescer a lista principal podia deixar o BO fora de todas as listas. Uma dependência de fila também era marcada como consumida antes de a submissão ser aceita. As alterações mantêm os BOs novos listados até um envio aceito, retornam erro de memória quando não é possível formar a lista, forçam revalidação após falha e preservam a dependência pendente até o ioctl ser aceito.

O driver de desenvolvimento compilou. No Galaxy, o teste de leitura/escrita com 128 alocações de host pointer e 200 submissões passou; também passaram 64 alocações com a otimização desativada e 64 no modo wrapper. Uma execução isolada da função real, com os locks substituídos por stubs e falha de `malloc` injetada, verificou snapshots repetidos, preservação dos BOs novos e tentativa posterior. Ela não simula a concorrência real nem erro de ioctl; os testes não comprovam que essas correções resolvem o RDR2. Um probe de filas foi ignorado por não encontrar família compute separada. A política para imports dma-buf permanece igual à anterior: tanto o Jim como o Quasar evitam listá-los por submissão na 940, pois a referência registra reinícios ao listá-los. Alterar essa política exige teste isolado e comparação com o kernel.

Foi gerada a candidata 0.4.9k com ThinLTO e biblioteca stripped, no formato solicitado de dois arquivos. A biblioteca exata do pacote passou no HAL e em BC1 com `QUASAR_RAM=1`; o driver interno exato também passou no teste de 128 host pointers, 200 submissões e verificação de dados. O aplicativo Winlator, os casos de falha no ioctl e o RDR2 permanecem sem teste para esse pacote. A opção `QUASAR_RAM=1` seleciona o driver interno e o perfil comprimido, sem BCnShim, para comparação com o perfil que o usuário lembra da 0.4.9a.
