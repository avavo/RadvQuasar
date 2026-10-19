# Revisão das 52 coincidências — 19/10/2026

A revisão continua a [rodada r4](port-policy-platform-r4-20261019.md).
O comparador original permanece inalterado e passa de **52 em 27 arquivos
para 28 em 21 arquivos**. O relatório de disposição revê cada uma das 52 linhas.
Não se afirma que o contador chegou a zero ou que sobreposição textual mede
autoria exclusiva.

## Alterações

- A identificação do modelo usa um enum Quasar único. A tabela de tradução
  duplicada foi removida. O enum intermediário Quasar antes usava 0/1/2; agora
  assume os IDs 0/3/8 já usados por `radeon_info::xclipse_model`, preservando os
  valores efetivos de seleção e os aliases de integração.
- O preenchimento da versão de IP usa a política já existente de normalização
  MGFX/VGH, preservando a correção específica das revisões Navi.
- O estado do passe NIR de descritores consulta o objeto do compilador, sem
  duplicar gerações de hardware e dois flags. Não há mudança dos valores usados
  na construção dos descritores.
- MAGELLAN e Navi31 compartilham o retorno já comum `gfx1100`. Não muda a ISA.
- O campo, a declaração e o helper de ETC2 nativo sem atribuição/consumidor
  foram removidos. Essa remoção não habilita ETC2 nativo nem altera os defaults.
- A identificação de módulos carregados passa pela política Quasar. A seleção
  do tratamento do Vulkan Wrapper mantém a comparação exata do nome do arquivo.
- Comentários obsoletos sobre membros e implementações anteriores foram retirados.

Das 24 ocorrências a menos, **sete** são texto de implementação/contrato
substituído, **12** são comentários retirados e **cinco** continuam no arquivo,
mas deixam o contexto contado. Esse último grupo não é apresentado como código
apagado. Os avisos de copyright/licença permanecem nos arquivos.

## Por que 28 continuam no comparador

| Ocorrências | Contrato preservado |
| --- | --- |
| 7 | Três exportações do carregador e quatro linhas da assinatura de release de imagem Android. Os nomes/API precisam continuar presentes. |
| 6 | Includes padrão e das bibliotecas usadas: DRM, registradores, utilitários do compilador, `stdint.h` e `stdlib.h`. |
| 4 | Campo/cópia de geração dos descritores e chamadas de construção de descritores com essa geração. |
| 2 | Identificador da família MGFX e seleção do layout de registradores GFX10. |
| 2 | Identidade da chave do decode BC e padding da chave do compilador. |
| 2 | Decoração SPIR-V de passthrough e o bit de metadados NIR correspondente. |
| 2 | Flag de build e consumidor do adaptador Samsung gralloc. |
| 1 | Estado de BO importado, consumido pelo gerenciamento de vida/residência. |
| 1 | Nome do callback genérico de opções já encaminhado ao cache Quasar. |
| 1 | Comentário genérico da medição de submit já implementada pelo wrapper Quasar. |

Apagar as entradas Vulkan quebraria o contrato do carregador. Renomear campos,
callbacks, macros ou mexer apenas na formatação para ocultar as outras
coincidências não substituiria um algoritmo. Por isso o relatório mantém
**28 coincidências brutas e nenhuma ocorrência sem decisão**, sem transformar
a revisão em certificação de origem independente ou de autoria exclusiva.

## Validação local

`test-port-identity.py` compara corpos reais e mantém os hashes das entradas:
1.048.576 decisões de modelo, 131.072 estados de IP, 64 caminhos de módulos e
quatro alvos de processador. O tamanho de 64 bytes da estrutura de compilação,
o offset da geração dos descritores e os IDs 0/3/8 são verificados.

Passam também as comparações Android/não Android de opções e bytes de cache,
o roteamento de formatos/planos/callbacks/descritores, clear/PM4, contrato da
plataforma e as oito configurações de integração DRM/cache/BO. São testes
locais com dependências externas simuladas, separados da execução GPU.

## Perfil e evidência nativa

O [perfil r5](../../quasar/radv-integration/vendored-mesa-port-policy-r5-20261019/source.json)
fixa 13.030 entradas: 15 existentes alteradas e um novo teste. O ID de build
do cache foi mantido para comparar o UUID e o comportamento com a biblioteca r4.

[Build, disposição das 52 ocorrências, controles nativos e logs](../../reports/audits/quasar-port-policy-r5-20261019/README.md).
Este candidato permanece separado do ZIP MM Memory r2 entregue e não muda a
seleção de driver do Winlator. Os runners registram temperatura sem corte
automático e não alteram controles térmicos do Android.

As perdas de qualidade e os limites de alias parcial dos encoders BCn não são
corrigidos por esta revisão. Não há medição nova de FPS em jogos, RAM sob
pressão, apresentação concorrente pelo compositor ou CTS completo.

## Resultado desta build

A compilação nova concluiu 874 etapas. A biblioteca stripped tem 18.150.240 bytes
e SHA-256 `6160cb322540faa0cdaa3b43be77817403369090bd03482ce251704c6a2f1c33`.
As quatro exportações, o UUID de cache, 317 linhas de capacidades e 153 valores
de features permanecem iguais aos da r4. Os 21 controles nativos passam.

Os 28 pares BCn preservam exatamente os pixels e o status de qualidade em
56 processos: 32 PASS e 24 FAIL contra a referência CPU, igualmente nas duas
bibliotecas. Os seis contadores GPU ficam em zero. Temperaturas registradas:
GPU 41–45 °C e bateria 37,3–37,5 °C, sem pausa automática. O patch isolado no
relatório permite revisar esta rodada separadamente das anteriores.
