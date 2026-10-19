# Contratos finais do port — r7, 19/10/2026

O comparador textual inalterado passa de **9 ocorrências em sete arquivos para
zero**, após a [r6](port-policy-runtime-r6-20261019.md). O escopo é o contexto
textual em arquivos Mesa alterados contra a referência pinada. Zero nesse
comparador não certifica autoria exclusiva, origem independente ou ausência
de conceitos compartilhados. Histórico, atribuições e licenças permanecem.

## Decisão para cada ocorrência

| Ocorrências | Mudança | O que se preserva |
| ---: | --- | --- |
| 1 | Contrato nomeado para geração dos descritores | Campo de 32 bits no offset 4 da chave de 64 bytes |
| 1 | Namespace Quasar para pipelines meta e chave compartilhada | Slot numérico e 12 bytes da chave de pipeline |
| 1 | Estrutura própria para a chave de hardware completa | Oito bytes, ordem dos campos e bits reservados nomeados |
| 1 | Seletor de quatro layouts de registradores de cor | Precedência MGFX/GFX e sequência exata de emissões |
| 1 | Metadado NIR `gs_copy_input` | Mesmo bit, largura e layout de `nir_variable_data` |
| 1 | Tabela comum para três regras SPIR-V de estágio/decoração | IDs do SDK, estágios aceitos e mensagens de erro |
| 3 | Mapas de exportação gerados das listas canônicas existentes | Três entrypoints ICD e `HMI` no Android |

Parte da rodada é mudança de schema, namespace ou nome de metadado. A tabela
não apresenta nove algoritmos substituídos. Os nomes Vulkan obrigatórios
continuam nas listas canônicas e na biblioteca. A retirada dos dois mapas
estáticos elimina sua manutenção duplicada; o gerador recusa declarações
inválidas, duplicadas e listas vazias, sem ampliar a visibilidade por wildcard.

O compilador e os consumidores leem `descriptors.generation`. A chave de
hardware extraída conserva os avisos do arquivo original. O slot antes
reservado ao decoder BC mantém o valor e passa a representar o namespace
Quasar; os outros valores do enum não mudam. A flag NIR descreve a cópia dos
inputs da geometria e é atualizada no parser, no lowering e nos testes.

O dispatcher de cores separa os layouts legado, compacto MGFX, estendido e
GFX9 com endereços de 64 bits. O dispatcher SPIR-V agrupa PerViewNV,
PerVertexKHR e PassthroughNV. Ambos preservam a precedência e as operações
anteriores. Comentários históricos que citam o caminho antigo da geração dos
descritores permanecem como contexto; o contrato atual está nesta revisão.

## Verificação local

`test-port-schema.py` extrai tipos e corpos reais do snapshot r6 e do fonte
atual, usando os headers AMD/NIR reais. O kernel, os helpers Vulkan de layout
e a escrita do command stream são dependências simuladas. A comparação cobre:

- 65.536 pares de bytes da chave do compilador;
- 65.536 pares da chave de hardware;
- 65.536 pares do layout NIR, incluindo flags vizinhas;
- 256 chaves meta, com programas/codecs distintos;
- 1.048.576 combinações de decoração/estágio, incluindo erros;
- 1.048.576 emissões de estado de cor, com flags, gerações e layouts variados;
- as listas completas de exportações Android e genéricas.

O comparador mantém o mesmo código e os mesmos limiares. Sua saída bruta,
os hashes de entrada e a decisão para cada ocorrência são publicados.

O [perfil r7](../../quasar/radv-integration/vendored-mesa-port-policy-r7-20261019/source.json)
fixa **13.034 entradas**: 18 alteradas, duas removidas e cinco adicionadas em
relação à r6. As remoções têm verificação explícita. Os perfis e testes datados
anteriores exigem suas entradas correspondentes; o teste desta rodada é
`test-port-schema.py`.

```powershell
python quasar/scripts/mesa-source.py --profile quasar/radv-integration/vendored-mesa-port-policy-r7-20261019/source.json
python quasar/scripts/test-port-schema.py --baseline <snapshot-r6> --mesa-build <build> --zig <zig.exe> --output <saida-nova>
```

[Build, revisão e evidência](../../reports/audits/quasar-port-policy-r7-20261019/README.md).
O candidato permanece separado do ZIP MM Memory r2 entregue. Os testes
registram temperaturas sem corte por temperatura/bateria e não mudam os
controles térmicos Android ou a seleção de driver do Winlator.

As perdas existentes dos encoders BCn e os limites de alias parcial continuam.
Não se afirma correção visual em jogos, ganho de FPS, economia de RAM medida,
CTS completo ou apresentação concorrente pelo compositor.

## Resultado desta biblioteca

A build nova conclui **875 etapas**, com 13.034 entradas verificadas após
compilar. Biblioteca stripped: **18,150,168 bytes**,
SHA-256 `0e7a4a588ea4e529757921683806e52bca55876fb43b16055746e69ce1bb0a0b`. As quatro exportações, o UUID de cache,
317 linhas de capacidades e 153 valores de features permanecem iguais aos da r6.

Passam 21 controles nativos e 32 frames Android de liberação, com zero pixels
errados. Os 28 pares BCn preservam pixels/status: 32 PASS e 24 FAIL contra a
referência CPU, igualmente nas duas bibliotecas. A matriz mantém BC5 ASTC
ligado, RGB9E5 e alias BC7 desligados, nos modos 0/1/2 e casos signed/sRGB adicionais.

No Android passam também a comparação de schema, **4.242 casos do NIR real com
validador de debug** e o parser SPIR-V real: geometria passthrough e fragmento
PerVertex aceitos; três combinações erradas de estágio/decoração rejeitadas.
A referência inválida PerView foi corrigida de 5265 para o ID 5272 extraído
do SDK, sem mudança de produção. Os controles schema/NIR já aprovados foram
reaproveitados. Mesh PerView válido fica coberto apenas pelo callback extraído.

Os seis contadores GPU ficam em zero. GPU 50–56 °C e bateria
42.2–43.9 °C, sem corte automático. A sonda Android
não abre compositor e mantém ADPF desativado.

## Validação ampliada do mesmo binário

A [rodada adicional](../../reports/audits/quasar-port-policy-r7-expanded-20261019/README.md)
registra 204 processos com estados do aparelho: **88 pares BCn idênticos** entre
r6/r7, 12 controles de descritores/resets, seis controles de sincronização,
oito controles de cache e dois SKIP na política padrão de filas. Upload assíncrono
e sincronização entre famílias usam opt-in somente nos processos das sondas.
Uma tentativa inicial parou no SKIP esperado e tem seu log privado fixado por hash.

Os quatro carregamentos de cache exigem criação sem recompilar e retornam oito
hits de pipelines GS, incluindo passthrough, em r6→r7, r7→r6 e na própria versão.
Os controles com cache vazio retornam `VK_PIPELINE_COMPILE_REQUIRED`.

Contra a CPU, são 59 PASS e 29 FAIL por driver, com as tolerâncias preservadas.
RGBA16F HDR fica exato; RGB9E5 perde precisão no padrão de grande faixa dinâmica.
Nos dois controles BC7 em modo 2, desligar o alias mantém os mesmos pixels,
sem explicar o desvio da conversão nesses casos. Os seis contadores continuam
zerados. Nenhuma nova biblioteca, alteração de produção ou troca de driver dos
apps foi feita nesta ampliação; FPS, memória de pico e jogos permanecem fora do teste.
