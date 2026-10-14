# Ghost of Tsushima — rejeição de Shader Model 6.6

Observação da abertura solicitada pelo usuário em 12/10/2026, no contêiner 1.
O diálogo mostra “Shader Model 6.6 support not detected”; o log do jogo registra
`[NxD3D] SM6.6 not supported`. O processo permanece no diálogo, sem evidência
de travamento de GPU nessa observação.

Foi consultado o mesmo driver selecionado, **Quasar 4 extensions fixed**, por
duas rotas. O probe só enumera e consulta propriedades/features, sem criar
device, alocar memória GPU, compilar shaders ou enviar comandos.

| Propriedade | ICD Quasar direto | Wrapper instalado |
| --- | --- | --- |
| subgroupSize | 64 | 64 |
| subgroupSupportedOperations (Vulkan11Properties) | 0x7ff | 0 |
| subgroupSupportedStages (Vulkan11Properties) | 0x3f3f | 0 |
| supportedOperations/stages (SubgroupProperties) | 0x7ff / 0x3f3f | 0 / 0 |
| Gate SM 6.0 do probe | passa | falha |
| Gates SM 6.5/6.6 do probe | passam | falham |

O VKD3D-Proton 3.0.1 observado no log usa operações e estágios de subgrupo
como pré-requisito para Shader Model 6.0 e superiores. Zerar essas propriedades
impede o anúncio de SM6.6, mesmo quando a lista de extensões contém os nomes
necessários. O fonte Wrapper de referência contém esse zeramento explícito
nas duas estruturas; o comportamento do binário instalado foi medido no probe.
O caminho correto para a correção é preservar as propriedades reais do ICD
compatível na ponte. Forçar VKD3D_SHADER_MODEL=6_6 apenas contorna a consulta,
sem validar tradução, compilação e execução dos shaders do jogo.

O atalho atual também perdeu o bloco `envVars` da tentativa de 09/10. O
processo não tem VKD3D_SHADER_MODEL; a configuração do contêiner ainda aponta
VKD3D 2.8, enquanto o log identifica 3.0.1. Isso deve ser tratado na próxima
correção, mantendo as propriedades anunciadas consistentes.

O celular usa o ZIP Quasar4 anterior, não o novo candidato RGB8/P010.
Wrapper instalado: `fd7e6efc219b63017dab830ccfb58f36d141faaa45b81bf128c7a2e85d0de7dd`.
O par Wine Vulkan voltou aos hashes originais. Nenhuma biblioteca instalada,
configuração do contêiner, atalho ou variável do jogo foi alterada nesta coleta.

Evidências: tela (`raw/screen.png`, arquivo privado local), log do jogo (`raw/game-log.txt`, arquivo privado local),
ICD direto (`raw/native.log`, arquivo privado local), Wrapper (`raw/wrapper.log`, arquivo privado local),
hashes (`raw/input-hashes.txt`, arquivo privado local), ambiente selecionado (`raw/environment-whitelist.txt`, arquivo privado local).

## Limite de uma correção somente no ICD

O usuário pediu uma distribuição que funcione por importação no celular, sem
exigir PC ou recompilação do Wrapper por cada pessoa. A verificação do caminho
de consulta mostrou esta ordem:

1. O Wrapper chama GetPhysicalDeviceProperties2 do driver, preenchendo o mesmo
   objeto de saída com os valores reais.
2. Depois do retorno, o Wrapper escreve zero nos campos de operações e estágios
   tanto de Vulkan11Properties quanto de SubgroupProperties.
3. O chamador recebe esses zeros e o VKD3D rejeita os gates de Shader Model.

A versão consultada não tem um override de ambiente para preservar esses
campos. Mudar os valores que o ICD devolve, seu vendor/driver ID ou os nomes
das extensões não contorna os dois zeramentos incondicionais. Não há um
callback Vulkan posterior ao retorno do Wrapper para o ICD corrigir a saída.

Não foi gerado um novo ZIP apresentado como correção desse erro. Uma solução
que alterasse pNext/sType do chamador, adulterasse código/retornos de outra
biblioteca ou forçasse SM6.6 sem a consulta correta não foi implementada.
Para uma distribuição por importação, a ponte corrigida precisa fazer parte
do pacote suportado pelo launcher ou de uma versão pronta do Winlator. Isso
dispensa compilação pelo usuário, mas exige mudar a ponte que realiza essas
escritas; um ZIP AdrenoTools contendo apenas o ICD não a substitui.

Fonte público de referência:
https://github.com/leegao/gamenative-wrapper/blob/b8663654f7eacad900d2a23958422c64878fdf79/src/vulkan/wrapper/wrapper_physical_device.c
