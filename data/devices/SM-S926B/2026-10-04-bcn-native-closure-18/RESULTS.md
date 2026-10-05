# BC1–BC3 — controle original concluído

2026-10-04, SM-S926B. Continuação da [revisão 17](../2026-10-04-bcn-native-review-17/RESULTS.md)
após retorno do ADB. **120/120 pares Quasar geom2 × Samsung idênticos byte a
byte, com a camada original do Ludashi em passthrough nativo.**
Não houve alteração do driver, ZIP, camada instalada ou configurações do launcher.

## Matriz comprovada

| Dimensão | Cobertura |
| --- | --- |
| Formatos | BC1 RGB, BC1 RGBA, BC2, BC3; todos UNORM/sRGB: 8 formatos |
| Upload/layout exercitado | tight 128×128; padded 257×129; mip 3 de 4 (64×32); offset de 8/16 B; tiny 1×1 |
| APIs | CopyBufferToImage, CopyBufferToImage2, CopyBufferToImage2KHR |
| Total | 8 × 5 × 3 = **120 pares**, 240 execuções nos dois controles |
| Resultado | **PROVEN no subconjunto:** exact_pairs=120, max_delta=0 |
| Safety | guard_violations=0; seis contadores GPU completos estáveis |

[production-comparison.json](production-comparison.json) registra matriz,
hashes de cada readback/log e resultado. O verificador exige também:

- pixels iguais entre as três APIs de upload, em cada formato/variante;
- alpha BC1 RGB=255, BC1 RGBA binário, BC2 em múltiplos de 17;
- readback do tamanho declarado e guards intactos;
- biblioteca carregada do diretório isolado e Properties/Properties2/3
  coerentes nos bits compartilhados **em cada driver**, não capabilities
  idênticas entre Samsung e RADV.

Os logs também foram conferidos: todas as 120 execuções Quasar carregam
`Wrapper(Quasar MAGELLAN Mesa 26.3.0-devel)` e as 120 do controle carregam
`Wrapper(Samsung Xclipse 940)`. Não é uma comparação de duas sessões Quasar.

## Pilha e preservação

Driver geom2 já existente: 0001–0022 + propostas 0023/0024/0025 revisado.
0024 mantém ID Samsung sob Wrapper; nenhum patch Mesa novo nesta rodada.

`production-layer/libbcn_layer.so` é cópia da biblioteca instalada no Ludashi,
verificada idêntica com `cmp`. O manifest privado seleciona essa cópia por
`./libbcn_layer.so` e declara API 1.3 para o teste; isso **não certifica suporte
da emulação da camada à API 1.3**. O arquivo instalado não foi substituído.
Wrapper modo 3, auto BCn ligado; BC1–BC3 ficam nativos, sem compute decode.
Variáveis de diagnóstico/teste valem só para os processos privados do harness.

A coleta `native-prod-quasar` da rodada anterior foi puxada intacta: 120 casos.
A sessão Samsung interrompida `native-prod-stock` foi preservada separadamente
(37 logs, último caso incompleto) e **não foi usada como controle completo**.
Um controle novo, `native-prod-stock-resume`, concluiu 120 casos.
Probe é o build `build-bcn-pattern-native-20261004-01`, conforme
[manifest](probe-build-manifest.json); não foi usado o fixture state revisado.

## Gabarito CPU e segurança

Vários logs individuais registram `bcn_pattern=FAIL` contra o decodificador
CPU simplificado: diferenças até 2 níveis UNORM e 4 após sRGB, iguais nos
dois drivers. O PASS acima vem do controle **Samsung byte a byte**, não de
ignorar guards, aumentar tolerância ou mudar as expectativas históricas.

GHG=1, GPF=1, GTO=0, GCF=0, GRH=0, GRF=0 antes/depois, sem incremento
em nenhuma execução validada. Os dois valores 1 vêm do incidente BC4
documentado na revisão anterior, **não desta retomada**. Não declarar
zero faults durante toda a investigação histórica.

[Amostras](samples/README.md) incluem logs integrais BC1 RGB/1×1/core e
BC3 sRGB/padded/KHR, mais contador antes/depois. Capturas integrais/arquivos
RGBA ficam no PC em `quasar/build-bcn-native-resume-20261004-01/raw/`,
ignorados pelo Git; os hashes são versionados. O transcript completo do
controle novo está em [stock-runner.log](stock-runner.log).

## Reprodução e limite da conclusão

```powershell
python quasar/scripts/compare-bcn-hardening.py <native-prod-stock-resume> <native-prod-quasar> --native-only --layer-directory production-layer
```

[63 testes host](host-tests.log) passaram; auditoria de navegação sem links
quebrados. Não se reexecutou 220/220 nesta retomada, pois nenhum código do
driver mudou: a evidência geom2 anterior continua separada.

**Revisão desse subconjunto concluída; não identificado novo defeito nativo
BC1–BC3 que justifique correção.** Manter 0024 e a camada de produção.
O hardening extra [0002](../../../../packages/bcn-layer/EXPERIMENTAL.md)
continua experimental e não foi instalado ou revalidado aqui.

Nearest/texture-to-framebuffer é o caminho exercitado. Filtering linear/
anisotrópico, arrays/3D, image→image/image→buffer, alias de views, streaming
concorrente, CTS e jogos nesta rodada: **NOT TESTED**. O erro externo RDR2
continua **FAIL relatado / causa OPEN**; este resultado não é um fix do jogo.
