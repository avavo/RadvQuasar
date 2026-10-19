# Reimplementação das políticas residuais do port — 19/10/2026

Registro da primeira rodada. O fonte atual inclui a
[segunda rodada](port-policy-integration-r2-20261019.md), com perfil próprio.
Os números e hashes abaixo identificam a primeira build validada.

O pedido foi revisar e reescrever os 190 trechos da comparação contextual no
padrão dos módulos Quasar. Os 190 foram examinados individualmente. A mudança
reimplementa a lógica modificável em módulos locais e mantém interfaces,
definições de hardware, dependências e avisos de terceiros. O número 190 mede
coincidências de texto, não 190 linhas de autoria exclusiva do Jim.

## Código alterado

| Grupo | Implementação e integração |
| --- | --- |
| Índice de pacotes PM4 | `quasar_register_packet_word` empacota índice e offset; `quasar_cmdbuf_register_sequence` calcula uma vez o deslocamento, confere a sequência e aplica o tradutor. O macro conserva o cabeçalho do pacote e as verificações de intervalo. |
| Resource-level de descritores | `quasar_gpu_resource_level` expressa a faixa de geração, exceção de família e restrição do núcleo híbrido em uma política testada. |
| CMASK | `quasar_gpu_cmask_bytes` decide o tamanho preservado ou zero, antes do cálculo de offsets. |
| Endereço do programa compute | `quasar_gpu_program_high` extrai os oito bits altos exigidos pelo registrador; os casos são comparados com o macro AMD. |
| Blend | `quasar_gpu_disable_blend_hints` reúne os motivos de desativação; o driver zera a tabela uma vez, preservando os hints nativos da 940 e o tratamento posterior de alpha-to-coverage. |
| Limpeza linear | `quasar_linear_clear.h` separa elegibilidade, repetição de texels em palavras de 32 bits e plano final. A integração RADV mantém a conversão de cor, barreiras e chamada de fill; falhas não alteram o plano de saída. |

A limpeza linear é uma adaptação histórica creditada ao Jim e foi incluída na
reimplementação embora o detector contextual não a incluísse nas 190 linhas.
As referências e os avisos históricos permanecem; a reimplementação usa o
comportamento anterior como referência e não estabelece origem clean room.

## Destino dos 190 trechos

| Decisão | Linhas |
| --- | ---: |
| Cabeçalho Google/Android e sua interface/licença preservados | 33 |
| Includes, build, definições e documentação preservados | 89 |
| Políticas reimplementadas nesta mudança | 10 |
| Interfaces/capacidades/bindings de hardware preservados | 38 |
| Controle comum ou integração já local/padrão preservados | 20 |
| Total revisado | 190 |

Os 38 bindings incluem campos de geração no cache/compilador, nomes públicos
Vulkan, atribuições de registros e declarações de capacidades. Os 20 restantes
incluem retorno de falha, uso do pool Quasar, chamadas dos decoders locais e
construção de descritores pela API Mesa. Alterar seus nomes ou constantes
somente para reduzir coincidências não reimplementaria um algoritmo.

A mesma comparação contra a referência fixa `e4b202e` passa de **190 linhas em
42 arquivos para 180 em 40 arquivos**. Esses números não medem porcentagem do
binário nem autoria exclusiva. Cada uma das 190 linhas e sua decisão estão no
[registro de revisão](../../reports/audits/quasar-port-policy-20261019/review.json).

## Validação

Os testes no host extraem os corpos reais da versão anterior, commit
`7e6e778bf3f518d2eeab4f1330707679e642e83a`, e da versão candidata. Dependências
externas são substituídas por stubs; os macros AMD vêm da build pinada.

- 589.824 comparações do clear real: aceitação/rejeição, bytes/padrão do fill,
  barreiras e alterações do command buffer iguais. Inclui todas as 524.288
  combinações de 19 flags, limites de tamanho e formatos de 0 a 128 bits.
- 131.072 pares de pacotes PM4 com cabeçalho, índice, remapeamento e argumentos
  de diagnóstico iguais.
- 1.024 casos de resource-level, 65.536 endereços de programa, 1.179.648 casos
  CMASK e oito modos de blend passam.
- A bateria existente de contrato de port, campos LOD/MSAA, memória, Android e
  sincronização também passa; o registro mantém as contagens de cada grupo.

Isso valida equivalência sob as dependências simuladas. A build Android passou
em 874 etapas, com quatro jobs; a identidade de 13.021 inputs foi verificada
novamente depois da compilação. A biblioteca stripped tem SHA-256
`f79778204b538fbf6881ef9191f6c4d884a08e5adbb4b0c6f5b4fd5fe764d94b`,
18.149.080 bytes, ELF64 AArch64 compartilhado. O
[registro de build](../../reports/audits/quasar-port-policy-20261019/build.json)
vincula o manifesto e os logs.

O Wi-Fi foi recusado pelo Windows com erro de socket 10013. A conexão USB
posterior permitiu executar nove controles nativos no SM-S926B/Xclipse 940:

- Versão anterior e candidata: limpeza linear em 11 casos, sem skips,
  verificando clear completo/parcial, pixels exatos e guardas de memória.
- Versão anterior e candidata: duas orientações de frontface, 40 casos compute
  de shared arrays e upload/desenho/leitura de imagens em quatro tamanhos,
  incluindo dimensões não potências de dois e 1920 × 1080.
- Candidata com `QUASAR_LINEAR_FILL_CLEAR=0`: os mesmos 11 casos de limpeza,
  como controle do caminho sem a otimização.

Todas as nove execuções retornaram zero e o marcador esperado. Os seis
contadores de falha GPU permaneceram iguais; temperatura GPU de 33 a 34 °C,
bateria a 31,4 °C e 35% de carga. Temperatura e bateria foram registradas sem
limite de pausa. O runner carregou as bibliotecas diretamente; o driver
selecionado no Winlator, a VPN e o firewall não foram alterados. A comparação
usa o binário anterior de SHA-256
`14cb16130a4169d8f23d8e1b5a903abe4ce6b512ec83055fd494817ee3f21ed9`.
[Resultados nativos e hashes dos logs](../../reports/audits/quasar-port-policy-20261019/native.json).

Esses controles não medem FPS nem confirmam compatibilidade em jogos. Não foi
realizada uma repetição completa de CTS ou de todos os testes históricos.
As pendências de alias parcial e do avaliador MM r2 continuam separadas desta
refatoração, conforme a [revisão do r2](mm-memory-r2-review-20261019.md).

## Reprodução

Use o perfil candidato
[vendored-mesa-port-policy-20261019](../../quasar/radv-integration/vendored-mesa-port-policy-20261019/source.json),
com 13.021 entradas. O perfil e o pacote MM Memory r2 entregue permanecem
preservados. Os defaults BCn e as variáveis continuam os do
[guia de configuração](../bcn-configuration.md).

```powershell
python quasar/scripts/test-port-policy.py `
  --zig C:/tools/zig/zig.exe `
  --mesa-build quasar/build-spiderman-alias-20261018/driver `
  --baseline-ref 7e6e778bf3f518d2eeab4f1330707679e642e83a `
  --output quasar/build-port-policy-review/policy-host
python quasar/scripts/test-port-contract.py `
  --zig C:/tools/zig/zig.exe `
  --mesa-build quasar/build-spiderman-alias-20261018/driver `
  --output quasar/build-port-policy-review/contract-host
```

O primeiro runner exige saída nova. Gere os headers Mesa do mesmo upstream
antes dos testes; a build anterior MM r2 tem esses headers. Para o driver, siga
o [guia de compilação](../../quasar/BUILDING.md), passando explicitamente
`-SourceProfile quasar/radv-integration/vendored-mesa-port-policy-20261019/source.json`.
`prepare-port-policy.py` só cria um perfil em diretório novo e recusa mudanças
fora dos sete inputs esperados. Não sobrescreve o manifesto entregue anterior.

Os probes nativos usam `vk-linear-clear-probe.c`, `vk-frontface-probe.c`,
`vk-shared-array-probe.c` e `vk-image-memory-probe.c` de `quasar/tools/`,
compilados com NDK r29 para `aarch64-linux-android34`. Os shaders necessários
são `fstri.vert`, `frontface.frag`, `perf-shared-bounds.comp` e `tex.frag`.
Os argumentos e variáveis de cada execução estão no relatório nativo; a
limpeza usa `<biblioteca.so> <diretório_spv>`, assim como frontface e shared
arrays. Image-memory recebe adicionalmente `1 0` (uma rodada, sem pressão
residente). O runner recusa outro workload ativo, verifica hashes transferidos
e os seis contadores GPU e encerra em falha/timeout; não altera controles
térmicos Android.
