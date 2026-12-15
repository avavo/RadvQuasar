# Quasar v0.4.9U: revisão de isolamento por SoC

Data: 2026-12-14
Base de comparação: primeira T, commit `6c31e3a7f0189412c4e07a0cb290a081e8787349`
HEAD na preparação: `9c79d3b8719cecaabb09664d35318bc66ff7cda6`

## Escopo revisado

O perfil de origem registra os caminhos alterados desde a primeira T, fixa hashes dos arquivos Mesa desse delta e verifica as entradas de origem do repositório. A revisão cobre ACO/NIR, identificação do SoC, WSI/sincronização, alocação e importação de memória, cache, gralloc e empacotamento.

## Separação entre Xclipse 940 e 540

- A identificação usa primeiro `external_rev`/`chip_rev` para separar `0x0260` (940) de `0x0230` (540), com `ro.soc.model` como fallback. O PCI ID compartilhado `0x73a0`, sozinho, não habilita mais ajustes específicos.
- Opções de compilador, barreiras VGT, sincronização e fallback SDMA agora usam uma lista explícita de modelos conhecidos. Um SGPU desconhecido não recebe tuning específico e é rejeitado pelo RADV Quasar como incompatível.
- O cache de pipeline inclui o modelo do SoC, além do build ID exclusivo da U; isso impede reutilizar cache da T/V ou da outra variante.
- Reciclagem de IB/BO e o atalho de residência de BO importado continuam 940-only, pois a validação dessas otimizações é específica da 940. A 540 não herda essa política de memória.
- Correções ACO/NIR compartilhadas só ativam a codificação híbrida e recursos Xclipse nos modelos 940/540 reconhecidos. As opções específicas de NGG/registradores permanecem 940-only onde a validação foi da 940.
- A interpretação Samsung de layout tiled é restrita à família de IDs/layouts 920/940. A 540 não passa pelo decoder DCC/tiled da 940. O fallback linear exige formato/layout reconhecido; falha de sincronização DMA-BUF interrompe a importação.
- O atalho de alocação linear Android fica restrito aos modelos Samsung suportados. Em Android, o perfil é obtido da propriedade real do SoC, ignorando override de ambiente destinado a builds host.
- O exercício de memória SGPU da ferramenta Quasar exige `chip_rev` exata da 940; o PCI ID compartilhado já não basta para executar uma sequência de alocação medida somente na 940.

## Mudanças desde a primeira T

| Área | Revisão incorporada na U |
|---|---|
| ACO/NIR | Mantém as mudanças de shader da T e os ajustes posteriores de exportação híbrida, máscara válida e lowering de descritores, com identidade de cache separada por variante. |
| Xclipse 540 | Acrescenta perfil/contexto ARIEL e correções de formatos/BCn e eventos; os atalhos de memória que só têm evidência para 940 não são aplicados à 540. |
| Memória | Usa limite adaptativo por headroom e poda o pool também na devolução do BO; os thresholds preservam reserva para o sistema. O pool de BO otimizado fica isolado na 940. |
| Android/gralloc | Inclui leitura controlada de layouts Samsung, validação de limites e fallback linear para formatos suportados; o decoder tiled é allowlist e falha fechado em erro de sync. |
| WSI e submissão | Restringe supressão de user fence, fallback SDMA, espera de fila e flags de eventos aos modelos explicitamente suportados. |
| Identidade/cache | Build ID novo e UUID de cache por modelo evitam colisão com artefatos anteriores e entre SoCs. |

## Comparação com JimVulkan

O Jim tem uma tabela de identificação mais ampla e documenta suporte para vários SoCs; a implementação Quasar desta U libera somente 940 e 540, então fica deliberadamente mais conservadora. A detecção do Jim considera revisão do chip e propriedade Android e prioriza a revisão do chip quando ela identifica um modelo. A U segue esse princípio, adicionando fallback fechado para os caminhos específicos do Quasar. [Código de identificação do Jim](https://github.com/JimVulkan/radv-xclipse/blob/main/src/amd/common/ac_gpu_info.c)

O Jim também usa `RADEON_FLAG_PREFER_LOCAL_BO` em BOs de evento GTT. A U mantém esse ajuste somente nos dois modelos conhecidos, junto da correção de eventos já incluída na linha V. [Código de eventos do Jim](https://github.com/JimVulkan/radv-xclipse/blob/main/src/amd/vulkan/radv_event.c)

O próprio quadro de releases do Jim indica que a 540 ainda precisava de tuning de desempenho em certas versões. Portanto, a revisão não conclui que um ACO/NIR seja universalmente mais rápido: o Jim oferece suporte documentado mais amplo, enquanto a U concentra as mudanças desta árvore nas duas variantes e evita extrapolar as otimizações 940 para a 540. [Releases e estado por SoC do Jim](https://github.com/JimVulkan/radv-xclipse/releases)

## Evidência e limites

- O alvo `src/amd/vulkan/libvulkan_radeon.so` compilou com build ID `13a12c16470643119dc3657afd1ebe57a6f77b0a`.
- Não foram executados testes de dispositivo, jogos ou CTS nesta U. A validação A56/540 citada em relatórios anteriores pertence ao binário V anterior e não certifica o hash desta U.
- A lista de modelos permitidos reduz cruzamento acidental, mas comportamento real de memória, imagem e stutter ainda precisa de medição em cada SoC.

## Asserção Wine `mmdevapi_private.h:120` (revisão estática)

- Os pacotes T e U contêm somente `meta.json` e `vulkan.quasar.so`. O ICD U depende das bibliotecas Android/Vulkan do sistema; não inclui Wine, `mmdevapi`, nem backend de áudio.
- O pacote T revisado tem ICD SHA-256 `60ea21fcb5bf11236190e7fcb63324ce21bbc7700bc1e9b5543c169d0764ece7`; a U anterior, preservada após o relato, tem `275a4ab5f10093a16cc3dd9233c2c6c01e065cc5401ec7378b218ce45ee44fe8`. A U corrigida/empacotada nesta revisão tem `05619f4a7bc373d3c46a8a7aa55a615d8eb99e7ef0eb0ffe6bdf2a83358ab7d8`.
- A busca no delta de código T→U não encontrou alterações em `mmdevapi`, chamadas Wine ou APIs de áudio. As únicas ocorrências de “wave” nas linhas alteradas são `wavefront_size` do hardware gráfico.
- Na fonte Wine, a linha é `assert(!status)` logo após `__wine_unix_call(...)`. Esse `status` é o NTSTATUS do despacho Unix. O resultado normal da operação de áudio fica em `params.result` (HRESULT), então a mensagem, sozinha, não prova que falta um dispositivo/backend de áudio: ela indica falha no despacho ou na execução Unixlib. Como várias operações chamam esse helper, a linha não revela qual operação falhou sem call stack. [Helper no Wine](https://github.com/wine-mirror/wine/blob/master/dlls/mmdevapi/mmdevapi_private.h), [exemplos de chamadas](https://github.com/wine-mirror/wine/blob/master/dlls/mmdevapi/client.c)
- A revisão estática não encontrou caminho direto do ICD Quasar para essa chamada de áudio. Isso não garante que o jogo não volte a acioná-la: diferenças no percurso ou no tempo de inicialização podem coincidir com a chamada. Não há base estática para alterar o código Vulkan como correção de áudio.
