# Validação ampliada da r7 — 19/10/2026

**88 pares de textura com pixels e status idênticos entre r6 e r7; 204 processos nativos com estados registrados.**
As 18 verificações de estado/sincronização e os oito controles de cache passam.
Dois controles de upload assíncrono na configuração padrão são SKIP, sem família compute dedicada.
A qualidade de imagem é registrada separadamente: **59 PASS / 29 FAIL por driver** contra a CPU.

- [Resumo e casos com perdas](summary.json), [matriz e estados do aparelho](device.json).
- [Cache real entre versões](cache-interchange.json): r6→r7 e r7→r6, além das duas recargas na própria versão.
- [Controles das perdas de HDR/alias](followups.json).
- [Logs dos 204 processos](native-logs/README.md), [hashes](native-logs/manifest.json).
- Builds de [BCn](bcn-build.json), [cache](cache-build.json), [sincronização](supplementary-build.json), [fixtures](fixtures.json).
- [13.034 entradas da produção conferidas](source-identity.json); [escopo da implementação r7](../quasar-port-policy-r7-20261019/README.md).

## Cobertura

A matriz padrão exercita oito formatos BC4–BC7, incluindo SNORM, HDR signed/unsigned e sRGB,
com mipmaps, vários níveis no mesmo upload, arrays, volumes, cópias parciais, linhas com preenchimento,
dimensões sem alinhamento de bloco e imagens pequenas: 64 pares.
Oito pares adicionais cobrem BC5 sem ASTC, BC4 R8, BC4 SNORM exato,
RGB9E5 ligado em BC6H unsigned/signed e alias BC7 em duas operações parciais.
Mais 12 pares usam BC1 RGB/sRGB, BC2 sRGB e BC3 sRGB com as APIs legacy/core/KHR;
um par usa upload BC3 na fila compute e leitura na fila gráfica.
Esse último e os seis controles de sincronização usam `RADV_XCLIPSE_SINGLE_QUEUE_FAMILY=0`
somente nos próprios processos. A configuração padrão preserva a família unificada.
A primeira tentativa parou na exigência da família dedicada após 84 pares completos;
seu log privado é fixado por hash em `device.json`, sem estados completos persistidos.
A retomada preserva os 84 pares e registra dois SKIP novos antes dos controles opt-in.
Os três pares de seguimento repetem HDR com RGB9E5 desligado e BC7 com alias desligado.
O caso BC4 SNORM usa modo 1, que já é decodificado: não valida o gating do override no modo 2.

Os 12 controles de estado combinam BC4/BC7 e três APIs, nas duas versões:
420 dispatches por processo, dois conjuntos de descritores, offsets dinâmicos,
push constants parciais, reset do command buffer e reset do pool, com guards intactos.
Os seis controles de sincronização cobrem submit sem command buffers com semáforos,
dependência compute→graphics e cadeias de 1/2/8/32/121/257 command buffers.

## Cache sem recompilação

Uma sonda nova salva um VkPipelineCache com pipelines GS comum e NV passthrough,
reabre o blob em outro processo e compara o desenho de ambos, incluindo guards e cobertura.
As quatro recargas exigem `FAIL_ON_PIPELINE_COMPILE_REQUIRED` e feedback
`APPLICATION_PIPELINE_CACHE_HIT` nos dois pipelines: **oito hits reais**.
Dois controles com cache vazio exigem `VK_PIPELINE_COMPILE_REQUIRED`.
O cache em disco Mesa permanece desligado em todos os processos.
Isso verifica estes pipelines GS; não comprova todo cache criado por jogos.

## Qualidade contra a CPU

Os resultados abaixo contam um lado de cada par; a r7 reproduz exatamente a r6.
PASS conserva as tolerâncias originais da sonda e não implica sempre igualdade bit a bit com a CPU.
FAIL permanece FAIL, mesmo quando as duas versões produzem os mesmos bytes.

| Formato | PASS | FAIL |
| --- | ---: | ---: |
| bc4 | 1 | 8 |
| bc4sn | 9 | 0 |
| bc5 | 3 | 7 |
| bc5sn | 8 | 0 |
| bc6u | 9 | 1 |
| bc6s | 9 | 0 |
| bc7 | 8 | 4 |
| bc7s | 8 | 0 |
| bc1rgb | 3 | 0 |
| bc1rgbs | 0 | 3 |
| bc2s | 0 | 3 |
| bc3s | 0 | 3 |
| bc3 | 1 | 0 |

Os detalhes de erro máximo, canais, pixels e flags estão em `summary.json` e nos logs.
Não houve aumento de tolerância nem alteração do encoder nesta rodada.

BC4 comprimido chega a 2/255; BC5 ASTC, 18/255. Os controles R8/RG8 chegam a 1/255,
dentro da tolerância existente. Os casos nativos BC1–BC3 sRGB chegam a 3/255 com
tolerância 2: são FAIL contra este oráculo CPU, iguais nas duas versões;
esta rodada não decide conformidade da precisão sRGB com uma referência independente.
BC7 modo 2 chega a 215/255 nestes padrões. Desligar o alias preserva os mesmos bytes
nos dois controles parciais: ele não explica o desvio observado nesses casos.

No [padrão HDR float](hdr-error-analysis.json), RGBA16F é idêntico à CPU.
RGB9E5 tem erro absoluto máximo 96 no par 65.504→65.408 e média 2,44269.
Dos 86.584 componentes RGB originalmente não nulos, 29.936 passam a zero no padrão sintético
com grande diferença de magnitude entre canais. Isso evidencia a limitação do expoente
compartilhado; não representa a distribuição das texturas de um jogo.
Com RGB9E5 ligado, BC6H signed permanece idêntico à CPU no teste float;
o controle unsigned com a flag desligada também é exato.

## Identidade e limites

r7: `0e7a4a588ea4e529757921683806e52bca55876fb43b16055746e69ce1bb0a0b`.
r6: `a89572cedb3c764befbdf47f4915aaeb309c6cc6006760f0093bc4ae83b29bc1`.
Os seis contadores de falha permanecem em zero. GPU [52.0, 56.0] °C;
bateria [43.8, 45.4] °C e [37, 40]%.
Temperaturas registradas sem corte automático; controles térmicos Android preservados.

Nenhum jogo foi executado e a seleção de driver dos apps foi preservada.
Não são medições de FPS, latência, pico de RAM, estabilidade longa ou CTS completo.
Não foi gerada outra biblioteca nem outro ZIP: esta é evidência adicional do mesmo binário r7.

## Reprodução

Usar um diretório de sessão novo, definir `QUASAR_ADB_SERIAL` localmente e compilar a sonda BCn
com [build-bcn-pattern-probe.ps1](../../../../quasar/scripts/build-bcn-pattern-probe.ps1).
Compilar também `vk-stall-probe.c` com NDK Android34/C11/O2 e `stall.comp` com glslang/Vulkan1.1
no subdiretório `probes`. O [runner ampliado](../../../../quasar/scripts/test-port-expanded-device.py)
recebe `--session` e `--adb`, exige as bibliotecas r6/r7 nos caminhos documentados
e recusa jogos ativos, saídas antigas, timeout ou mudança dos contadores GPU.
Após o SKIP esperado no default, usar a [retomada documentada](../../../../quasar/scripts/resume-port-expanded-device.py),
que preserva os dados e habilita famílias separadas apenas nas sondas que as exigem.
Depois de seu PASS, executar os [controles de qualidade](../../../../quasar/scripts/test-port-expanded-followups-device.py)
com a mesma sessão. Compilar a [sonda de cache](../../../../quasar/scripts/build-cache-reuse-probe.py)
no subdiretório `cache-probe`, usando `--compiler`, `--glslang`, `--output`, e executar o
[runner de cache](../../../../quasar/scripts/test-port-cache-reuse-device.py) com a mesma sessão.
