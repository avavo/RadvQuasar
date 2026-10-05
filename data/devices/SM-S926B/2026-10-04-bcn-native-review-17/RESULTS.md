# BC1–BC3 — revisão prioritária, 2026-10-04

Solicitação: revisar principalmente BC1/BC2/BC3. O escopo inicial de hardening
da camada BCn foi amplo demais; permanece separado e **experimental**.
Não houve troca da camada instalada, configuração de container ou pacote de produção.
O usuário retirou o aparelho: **ADB encerrado, continuação offline**.

**Continuação posterior:** [retomada 18](../2026-10-04-bcn-native-closure-18/RESULTS.md)
fechou 120/120 pares com a camada original. O restante deste arquivo
preserva o estado desta execução interrompida, inclusive a comparação OPEN
naquele momento; os 72 pares aqui continuam pertencendo à camada experimental.

## Resultado comprovado e limite

**PROVEN neste subconjunto:** 72/72 readbacks BC1–BC3 do geom2 idênticos,
byte a byte, ao Samsung no mesmo S926B. Verificador:
[native-comparison.json](native-comparison.json). Também exige equivalência
entre os três nomes de upload, guards intactos, consulta de formato coerente
e contadores GPU completos estáveis por execução.

| Cobertura dos pares completos | Casos |
| --- | --- |
| BC1 RGBA, BC2, BC3; UNORM e sRGB | 6 formatos |
| Tight 128×128; padded 257×129; mip 3 de 4; offset de um bloco | 4 variantes |
| CopyBufferToImage, CopyBufferToImage2, CopyBufferToImage2KHR | 3 APIs |
| Comparação Quasar × Samsung | **72/72 exatos**, max_delta=0 |

Esses pares usaram **a camada experimental build 07 em passthrough nativo**,
com `BCN_COMPUTE_AUTO=1`, Wrapper modo 3 e ID Samsung do 0024. Não são prova
da emulação BC1–BC3 nem da substituição segura da camada em jogos.
O programa renderiza a textura com nearest em RGBA8 e lê o resultado;
não é CTS ou cobertura completa de filtering/anisotropia.

O gabarito CPU simplificado marca vários casos nativos como FAIL: ele difere
do decodificador Samsung em até 2 níveis UNORM e 4 após sRGB. **Não se relaxou
a tolerância para declarar PASS**: os pixels stock e Quasar foram comparados
diretamente, exigindo diferença zero. Isso refuta uma diferença Quasar/stock
nesses casos, não certifica a aproximação CPU nem toda precisão da especificação.

## Controle com a camada original — incompleto

Uma cópia da `libbcn_layer.so` **original instalada no Ludashi** foi colocada
em diretório privado, sem substituir o arquivo instalado. O manifest privado
usa caminho `./libbcn_layer.so` para impedir carregar outra cópia pelo loader.

A matriz ampliada inclui os 8 formatos BC1 RGB/RGBA, BC2 e BC3, UNORM/sRGB,
5 variantes (as quatro anteriores + 1×1), 3 APIs: **120 casos por driver**.
Quasar terminou a coleta, sem alteração dos contadores; o controle Samsung
foi interrompido durante BC2/padded quando a conexão foi retirada.
**Comparação 120/120: OPEN.** Os readbacks dessa rodada continuam no diretório
privado do aparelho e ainda não foram puxados. O transcript não substitui
os readbacks para a comparação final. Não misturar esses 120 casos com os
72 pares completos acima.

## Revisão estática

Árvore Mesa do geom2, base `e1f3f372` + série/propostas até 0025:

- `src/amd/common/ac_formats.c`: BC1 RGB/RGBA usam BC1; BC2 e BC3 têm seus
  formatos próprios. sRGB é selecionado pelo formato numérico, não por
  conversão adicional de shader aplicada aos texels nativos.
- `src/amd/vulkan/radv_formats.c`: `radv_bc_emulation_format` só mapeia
  BC4–BC7; BC1–BC3 não entram na emulação Mesa mesmo com `emulate_bc`.
- `radv_image.c`: planos escondidos são condicionados ao formato emulado;
  BC1–BC3 conservam a imagem comprimida. Revisados layout e seleção de formato.
- `meta/radv_meta_copy.c`: decode posterior ao upload só para formatos
  emulados. Revisados alinhamento por blocos e extensão das cópias.
- 0024: ID Samsung sob Wrapper evita a emulação defeituosa BC1–BC3 do
  launcher, preservando o fix comprovado do Cuphead.

**Não foi encontrada uma violação nova que justifique patch nativo BC1–BC3.**
Não reativar a emulação desses formatos para “corrigir” um erro não observado.
O `ERR_GFX_STATE` externo do RDR2 continua **FAIL relatado / causa OPEN**;
estes testes não executam o jogo e não excluem qualquer outro caminho gráfico.

## Segurança e incidente preservado

No início do experimento amplo, um manifest com basename em vez de caminho
relativo carregou a camada antiga instalada. Um teste **BC4/core**, não
BC1–BC3, retornou preto e incrementou GHG/GPF de 0 para 1. A bateria parou.
Foi corrigido o isolamento do teste (`./libbcn_layer.so` e diretório no início
de `LD_LIBRARY_PATH`), não a camada instalada.

Depois disso, cada execução completa salva/checa todos os contadores:
GHG=1, GPF=1, GTO=0, GCF=0, GRH=0, GRF=0, sem incremento nos pares validados.
Não declarar que a sessão inteira teve zero faults. O capture desse incidente
foi preservado no arquivo privado junto aos readbacks, sem nova reprodução.

## Arquivos, reprodução e pendências

- Probe/build: `quasar/tools/vk-bcn-pattern-probe.c`,
  `quasar/scripts/build-bcn-pattern-probe.ps1`; BC1 RGB/RGBA, sRGB, copy2/KHR,
  offset não alinhado a SSBO, tiny e consultas Properties2/3.
- Execução: `run-bcn-layer-ab.sh`, `run-bcn-hardening-matrix.sh`; paths do app
  exigidos explicitamente, layer isolada e interrupção por mudança de contador.
- Comparação: `compare-bcn-hardening.py`; controle stock exato para nativos,
  guards, tamanhos, isolamento, alpha RGB/BC1/BC2 e equivalência entre APIs.
- Host: [63/63 testes](host-tests.log) de comparação/auditoria/diagnóstico/regressão
  de verificadores; build final do probe com warnings como erros e shell syntax PASS.
  Probe com fixture revisado compilado offline, **NOT TESTED GPU**.
- Readbacks/logs integrais salvos no PC:
  `quasar/build-bcn-hardening-20261004-08/native-review-raw/{final-quasar,final-stock2}`,
  ignorados pelo Git. O JSON versiona hashes dos pixels e dos logs; amostras
  em [samples](samples/README.md). Manifests versionados distinguem os probes
  dos controles stock/Quasar, a matriz nativa interrompida e o build offline.
  [Replay experimental](experimental-replay.json) registra hashes/base e
  explicitamente `android_gpu_retest=NOT_TESTED`.

Revalidar os 72 pares já salvos:

```powershell
python quasar/scripts/compare-bcn-hardening.py <final-stock2> <final-quasar> --native-only --formats bc1 bc2 bc3 bc1s bc2s bc3s --variants tight padded mip unaligned
```

Quando o ADB voltar: puxar a coleta `native-prod-quasar`, preservar a sessão
Samsung interrompida e completar um controle novo com layer original.
Comparar com `--native-only --layer-directory production-layer`.
Arrays/3D, cópias image→image/image→buffer, alias de views, linear filtering,
streaming concorrente e jogos continuam **NOT TESTED nesta revisão**.
220/220 permanece prova da rodada geom2 anterior, **não foi reexecutado aqui**.

O [candidato 0002 da camada](../../../../packages/bcn-layer/EXPERIMENTAL.md)
não modifica a composição geom2 e não foi instalado/promovido.
