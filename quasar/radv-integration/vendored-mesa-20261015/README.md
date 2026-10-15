# Mesa mantido diretamente no Quasar — 15/10/2026

A fonte principal passa a ser [`mesa/`](../../../mesa/), baseada no commit `3c51dc0c602d6370e18ac1bfe7e6f6c68416fbbf` do Mesa. A versão nominal continua `26.3.0-devel`; a revisão mudou em relação a `e1f3f372c4a661cd0e71a0cdafc4d469d56ecf35`, de setembro. Não é necessário montar patches sobre um checkout temporário para a nova build.

O [manifest](source.json) confere 13.007 arquivos: a árvore upstream completa, adições locais e inputs Quasar. Há 12.917 arquivos no archive de origem, nenhuma ausência e 148 arquivos Mesa alterados/adicionados. Os diretórios upstream com restrição de edição foram comparados e preservados. O hash do archive original é `9d08447bc10a5ca8671866efba62c009c2e7762cf160fe77312da7e1c1fd7bac`. Symlinks necessários ao build Windows foram materializados; os avisos e licenças originais permanecem.

## Build

```powershell
python quasar/scripts/mesa-source.py
./quasar/scripts/build-vendored-mesa.ps1 `
  -OutputDirectory quasar/build-local-mesa `
  -GlslangDirectory C:/tools/glslang/bin `
  -PythonPackages C:/tools/meson-python `
  -Ninja C:/tools/meson-python/bin/ninja.exe
```

Usar NDK r29/API 34, Python com Meson/Mako/Packaging e glslang 16.6.0. O script verifica as fontes antes de configurar uma pasta nova. Libdrm/expat/zlib continuam dependências Meson com identidades fixadas nos wraps; seus diretórios extraídos e caches de download não são a fonte Mesa versionada.

A build limpa e a incremental produziram as mesmas seções ELF, exceto `.note.gnu.build-id`, calculada também a partir das informações de debug antes do strip. A entrega usa o binário de hash efetivamente testado; não há promessa de reprodução idêntica byte a byte entre diretórios distintos.

## BCn e autoria

O decoder/meta do Jim em `e4b202ed06e1cf0170d436e01b0ff633036de7d6` foi integrado como referência inicial, com copyright e licença preservados. A integração exigiu correções de API, cópias, layout da estrutura de imagem, formatos de storage e descritores EAC. Isso não é uma implementação sem código do Jim.

Os quatro formatos BC4/BC5 exatos já usam o novo [`quasar_rgtc_decode.comp`](../../shaders/quasar_rgtc_decode.comp), com variantes por canal, sinal e dimensão. A política de armazenamento é própria. BC6H, BC7 e carriers comprimidos ainda usam partes do decoder de referência; substituí-los integralmente por código próprio é a etapa seguinte, com comparação dos pixels preservada.

| Opção | Comportamento |
| --- | --- |
| `QUASAR_BCN_COMPRESSED=0` | Padrão: R8/RG8, RGBA8/sRGB e RGBA16F; preserva os blocos BC originais. |
| `QUASAR_BCN_COMPRESSED=1` | Experimento BC4 UNORM no alpha do BC3, com swizzle R←A. |
| `QUASAR_BCN_COMPRESSED=2` | Referência comprimida BC3/EAC para comparar a proposta do Jim; inclui perdas de recompressão. |
| `QUASAR_WAVE64_FALLBACK=1` | Seleciona a alternativa readlane e impede o fast path de permutação entre metades. Desligado por padrão. |

As opções têm equivalentes `debug.quasar_bcn_compressed` e `debug.quasar_wave64_fallback`. A identidade do cache inclui as escolhas, além da ABI `quasar-mesa-bcn-wave64-abi-v8`. Aliases BC5/BC7 que substituem o bloco original ficam desligados por padrão para conservar cópias de volta como BC.

O BC4→BC3 apresentou até 2 níveis de diferença em 255. EAC apresentou até 9 no BC5 UNORM e 8 nos casos assinados; BC7→BC3 apresentou perdas maiores nos padrões sintéticos. Por isso, “integrado” não significa que todos esses caminhos foram escolhidos como padrão de qualidade. Não se aumentou a tolerância dos testes para transformar essas perdas em aprovação.

## Faltantes do Jim e command buffer

| Item da auditoria | Resultado |
| --- | --- |
| BCn/carriers/uploads | Referência integrada, descritores EAC corrigidos; exato por padrão e alias opt-in. |
| Wave64 | Alternativa implementada e testada. Tanto o caminho nativo anterior quanto o fallback passaram na 940; defeito relatado externamente não foi reproduzido. |
| Gralloc GPU-only | Política própria da v0.3.3 preservada; uso CPU não é imposto a buffers protegidos. |
| Scratch, prefetch, ponteiros HS/GS, cópias BC e interpretação sRGB | Equivalentes existentes preservados no rebase. |
| Fill-clear, cache de opções e limites NIR | Correções e otimizações das v0.3.5–v0.3.7 preservadas. |
| Pacing/ACK do 920 | Não aplicado à 940 sem evidência de equivalência do scheduler/kernel. |
| RT, limites de offsets e streamout legacy | Diferenças classificadas como experimentos que exigem reprodução na 940; não ativadas por semelhança textual. |

O Mesa novo moveu a emissão dos barriers para `ac_barrier.c`. A migração inicial perdia o protocolo PWS da 940. O código foi adaptado para preservar a sequência de drain/RELEASE/ACQUIRE já usada pela v0.3.7, incluindo profundidade e invalidação após uploads BC. Os probes de estado, cópias, desenho, arrays, HDR e OIT passaram; a suspeita sobre manchas do RE2 não foi reproduzida nem declarada resolvida.

Resultados e limites estão na [entrega](../../../packages/quasar940-adrenotools/quasar4-mesa-runtime-20261015/README.md) e na [auditoria de runtimes](../../../docs/investigations/runtime-audit-20261015.md). Os perfis de patches antigos permanecem como histórico de reprodução.
