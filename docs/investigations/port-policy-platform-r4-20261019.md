# Quarta rodada das políticas do port — 19/10/2026

Esta rodada reduz as coincidências contextuais de **102 em 33 arquivos para
52 em 27**, continuando a [terceira rodada](port-policy-routing-r3-20261019.md).
O histórico do comparador é 190 → 180 → 155 → 102 → 52. O número não mede
autoria exclusiva, linhas de algoritmo reescritas ou porcentagem do binário.

## Mudanças

| Área | Implementação |
| --- | --- |
| Propriedades Android | `quasar_read_property` concentra a API do sistema, garante terminação e limita a cópia ao destino. Os consumidores mantêm a precedência original das variáveis, incluindo a distinção entre variável ausente e vazia. |
| Diagnóstico de build | O marcador e seus fallbacks ficam no módulo de diagnóstico, com o mesmo tag, prioridade e nível de API. O marcador de frame e o hint ADPF também compartilham uma função, mantendo a ordem. |
| Cache | A assinatura específica da plataforma e a escolha do diretório passam pela API Quasar. As três strings de política, os terminadores e a sequência de dados do fingerprint permanecem iguais. |
| Memória | A leitura da reserva e a distribuição do orçamento ficam nas políticas Quasar; os índices dos heaps auxiliares passam a uma estrutura única. A consulta não reduz o tamanho dos heaps. |
| Sincronização | O preparo e a exportação do sync-file compartilham um fluxo com propagação de erros; as esperas Vulkan de fences e semáforos compartilham o mesmo wrapper de medição. |
| BOs e diretórios | A seleção de residência elimina retornos redundantes; o caminho privado de cache é lido uma vez. Comentários que citavam a implementação antiga do cache de IB foram retirados. |
| NIR | A preparação das interfaces agrupa split de cópias, split de membros e expansão de passthrough, nessa ordem. O ponto na sequência de passes é preservado. |

Das 50 coincidências eliminadas, **quatro** correspondem a texto de código ou
contrato de dados substituído, **13** a includes/diretivas substituídos e
**21** a comentários retirados junto à refatoração. Outras **12** continuam no
arquivo, mas deixam o contexto contado pelo comparador. As funções alteradas
envolvem mais código que essas quatro linhas coincidentes; esse dado não deve
ser apresentado como 50 linhas de algoritmo Jim removidas. Nenhuma coincidência
nova foi encontrada. Interfaces Vulkan, avisos de licença e campos de chave de
cache que precisam permanecer não foram renomeados para baixar a contagem.

## Comparações locais

`test-port-platform.py` extrai funções e blocos reais do snapshot anterior e do
fonte atual. Em cada uma das configurações Android e não Android, passam:

- 909 acessos de propriedades, incluindo limites do buffer e guardas;
- 648 combinações de opções, comparando driver ID, Wrapper BC e extensões;
- oito combinações de dados da assinatura de cache, incluindo falha do fingerprint;
- 131.072 relatórios de orçamento, incluindo memória desconhecida, o limite de
  9 GiB e reservas inválidas;
- 1.296 sequências de exportação, incluindo fallback de disponibilidade e errno;
- 16 decisões de residência, oito esperas perfiladas, dois marcadores de frame
  e 48 sequências de preparação NIR.

As dependências externas são simuladas. O teste compara os bytes fornecidos ao
hash de cache, sem substituir a verificação nativa de BLAKE3/UUID. Também passam
as suítes anteriores de contrato, clear/PM4, integração e roteamento, além das
nove configurações do módulo de diagnóstico.

O módulo NIR real foi compilado contra Mesa e executado no Android com o
validador de debug: **4.242 casos**, incluindo 4.096 combinações de swizzle e
40 entradas compactadas de passthrough. O teste de geometria agora usa a
preparação agrupada. Sua segunda verificação continua exigindo que não haja
nova expansão de passthrough; a preparação inteira pode fazer progresso ao
separar as cópias criadas na primeira expansão, portanto não se exige que ela
seja idempotente nesse ponto.

## Build e evidências

O [perfil r4](../../quasar/radv-integration/vendored-mesa-port-policy-r4-20261019/source.json)
fixa 13.029 entradas: 25 existentes alteradas e quatro novas. As entradas novas
incluem o teste NIR, que não era fixado pelo perfil anterior, e o wrapper Vulkan
de sincronização. O ID de build usado no cache permanece o da rodada anterior.

[Identidade da build, resultados nativos, pares BCn e logs](../../reports/audits/quasar-port-policy-r4-20261019/README.md)
registram o binário efetivamente testado. Os testes não alteram a seleção de
driver do Winlator, as configurações de VPN/rede ou os controles térmicos do
Android. As temperaturas são registradas sem corte automático.

Esta rodada preserva os defaults e as perdas conhecidas dos encoders BCn.
Equivalência de readbacks não aprova a qualidade dos casos que já falhavam
contra a referência CPU. Não há medição nova de FPS em jogo, RAM sob pressão,
apresentação concorrente pelo compositor ou CTS completo.

## Resultado nativo desta rodada

A build concluiu 874 etapas. A biblioteca stripped tem **18,150,128 bytes**
e SHA-256 `b22e106b9b78d8b25162064f701d1dc7d10b34628be6759119458e2e0770f168`. As quatro exportações dinâmicas
permanecem iguais às da biblioteca r3; o perfil foi verificado novamente após
a compilação. Passam os 21 controles nativos. O UUID de cache, as 317 linhas
de capacidades e os 153 valores de features permanecem iguais.

Os **28 pares BCn** têm pixels idênticos byte a byte, nos modos 0/1/2 para
BC4, BC5, BC6H unsigned e BC7 em uploads tight/cópias entre imagens; há quatro
pares adicionais signed/sRGB no modo 1/tight. BC5 ASTC fica ligado nos três
modos; RGB9E5, alias BC7 e as opções exact signed/sRGB ficam desligados nesta
matriz. São 56 processos: **32 passam e 24 falham** contra a referência CPU,
com os mesmos resultados nas duas versões. Os limites existentes de alias
parcial e dos encoders permanecem.

Os seis contadores de falha GPU permaneceram em zero. A GPU variou de
39 a 52 °C e a bateria de 33.7 a 35.8 °C, sem
pausa automática. Nenhum jogo ou configuração do Winlator foi alterado.

## Reprodução

Use o perfil r4 explicitamente com o [guia de build](../../quasar/BUILDING.md).
`prepare-port-platform.py` deriva um perfil novo e recusa sobrescrever o
anterior. Preserve um snapshot dos arquivos r3 antes de aplicar a alteração.

```powershell
python quasar/scripts/test-port-platform.py `
  --baseline CAMINHO_DO_SNAPSHOT_R3 `
  --zig C:/tools/zig/zig.exe `
  --output NOVA_SAIDA
```

Os caminhos do snapshot começam na raiz do repositório. O relatório do teste
registra hashes dos corpos e headers utilizados. Os relatórios nativos
identificam bibliotecas, sondas, ambientes e logs separadamente dos testes locais.
