# Cuphead / perf6 — retorno da classe de corrupção BC3 (2026-10-06)

## Estado

**Perf6 original: TESTED / FAIL visual.** Usuário confirmou o pacote e
relatou o mesmo padrão antigo, piorado. Captura do processo confirma o SO
do perf6 sob `com.winlator.vanilla`, DXVK `v2.7.1-1-gplasync`, camada BCn e
Wrapper. Não é a app Ludashi da validação de 03/10.

**PROVEN no reproducer:** seleção de BC1–BC3 por nome na biblioteca instalada
rejeita o nome Quasar atual e causa corrupção no upload BC3/core.
**IMPLEMENTED:** 0039/perf6-r2, replay/build e testes abaixo.
**Cuphead no r2: TESTED / FAIL visual**, em duas aberturas. A causa restante
é OPEN. Não transferir o PASS da sonda
para menu/loading/gameplay/transições/HUD/personagens/background/partículas.

## Coleta e A/B inicial

- [Captura inicial](capture/perf6-before.png) e
  [captura após forçar o ID](capture/perf6-forced-id.png): ruído colorido em
  colunas sobre a cena. Sem análise de FPS pelo número isolado do HUD.
- PID da sessão com logs: 26392. Ambiente observado:
  `RADV_XCLIPSE_DRIVER_ID=samsung`, `BCN_COMPUTE_AUTO=1`,
  `ENABLE_BCN_COMPUTE=1`, `WRAPPER_EMULATE_BCN=3`, `WRAPPER_USE_BCN_CACHE=1`,
  `WRAPPER_RESOURCE_TYPE=auto`. Sem ativação ASTC no ambiente coletado.
- O [trecho do log](raw/cuphead-forced-id-excerpt.log) confirma
  `driverID=samsung (forced)`, mas o glitch persistiu. **REFUTED:** falha de
  detecção do Wrapper pelo 0024 como explicação suficiente para este caso.
- Mesmo log: ADPF indisponível por falha ao carregar libandroid/libsqlite.
  Não atribuir ganho de FPS a hints que não foram aceitos nesta sessão.
- Logs completos/maps/environment permanecem privados em
  `quasar/build-cuphead-perf6-regression-20261006-01/`. O log launcher das
  14:45 era RDR2 antigo de outra app; não foi usado como log deste Cuphead.

## Comparação com a correção antiga

Em 03/10, as bibliotecas do Ludashi consultavam driverID; o 0024 manteve
BC1–BC3 nativos e o visual5 resolveu o jogo, comprovado naquela pilha.
[Resultado histórico](../2026-10-03-cuphead-bcn-layer-14/RESULTS.md).

A camada instalada agora é outra: 1.052.456 bytes, SHA256
`6ab820187c44b766224529b96f42198dd8db8c14a6fbe36cc11db9f953ef3d9e`.
Inspeção ELF do binário real, não extrapolação do upstream:

- `is_supported_bcn_format` chama `is_xclipse(deviceName)` no ramo S3TC/AUTO;
- `is_xclipse` faz lowercase e `strstr(..., "xclipse")`;
- exporta `BCnLayer_CmdCopyBufferToImage`, mas não o hook CopyBufferToImage2;
- seu nome observado `Wrapper(Quasar MAGELLAN Mesa 26.3.0-devel)` não passa.

O [probe CPU](../../../../quasar/tools/bcn-layer-name-probe.c) carregou
**essa mesma biblioteca** e chamou o predicado exportado. 6/6 conforme o
[log](raw/name-predicate.log): atual direto/Wrapper rejeitados; novo nome
direto/Wrapper e Samsung aceitos; PHOENIX sem Xclipse rejeitado. GPU=0.
Não depende de suposição sobre qual commit upstream gerou o binário.

## Correção e A/B causal GPU

[0039](../../../../quasar/radv-integration/mesa-26.3-devel/wrapper-device-name-20261006/README.md)
acrescenta a identidade real `Xclipse 940` ao nome Quasar, somente no 940.
Arquivo Mesa único: `src/amd/vulkan/radv_physical_device.c`. O 0024 e todos
os fixes de formato/shader/geometry/scratch/PWS/lifetime/espera permanecem.
Não altera byte algum do upload ou dos shaders para mascarar o ruído.
É compatibilidade com a seleção de hardware da camada legada, não correção
dos hooks CopyBufferToImage2/KHR dessa biblioteca externa. Override drirc
de nome continua soberano; nomes customizados sem Xclipse têm esse limite.

Jogo encerrado pelo usuário e ausência do processo conferida antes dos testes.
Sonda recompilada da fonte atual com NDK r29/API34 e `-Werror`.
[Build](probe-build-manifest.json).
Mesmo loader/Wrapper/cópia privada da camada instalada, modo BCn=3,
AUTO=1, ID Samsung forçado, cache de shaders desligado e ADPF=0 nos dois.
**Baseline é perf6-r1; candidato é r1 + somente o 0039.** O 0038 ADPF está
nos dois lados, sem hints: não contamina o A/B de nome.

| BC3 tight, 128×128 | Legacy | CopyBufferToImage2/core |
| --- | --- | --- |
| perf6-r1, nome antigo | PASS, max_delta=1 CPU | **FAIL: wrong=16384/16384, max_delta=255** |
| perf6-r2, nome com Xclipse | PASS, max_delta=2 CPU | **PASS: wrong=0, max_delta=2 CPU** |
| Samsung stock | controle core | PASS, mesmo readback do r2 |

Readbacks r2 legacy/core e Samsung core são byte-exatos. Guards zero,
seis contadores GPU sem incremento nas cinco execuções.
Isso isola nome → seleção da camada → falha do caminho core, a mesma
classe de blocos crus na imagem substituta demonstrada na investigação antiga.
Não é prova de regressão no decodificador nativo, nem motivo para reverter
0030/0031/0032 ou os fixes de GPU.

## Regressão nativa e host

8 formatos BC1 RGB/RGBA, BC2 e BC3 UNORM/sRGB × tight/padded/mip,
upload core: **24 pares Samsung/r2** (48 execuções).
R2: **24/24 byte-exatos**, `wrong=0 exact_diff=0 max_delta=0 tolerance=0`,
guards zero, seis contadores estáveis.
[Resumo](raw/matrix-summary.log).
O controle CPU do Samsung em sRGB apresenta diferenças de até 4 LSB;
isso não foi ocultado ampliando a tolerância: o oracle final é Samsung exato.

[Logs, contadores e readbacks](raw/probe-logs-readbacks.tar.gz): 53 execuções
(cinco A/B iniciais + 48 da matriz), sem SOs/shaders de jogo. Fonte do
[runner](../../../../quasar/scripts/run-cuphead-name-ab.sh): recusa Cuphead
aberto, alias KHR, formatos fora de BC1–BC3 e para se os contadores mudarem.

- Replay **39 patches / 114 arquivos PASS**, base Mesa exata:
  [replay39](replay39.json).
- Build ICD Android incremental 3/3, sem erros nos arquivos alterados.
- Contratos host **30/30 PASS**: 0039, ADPF0038, BC0030/31/32.
  Testes host não são uma nova regressão geral GPU/CTS.
- 0038 mantém seus 55 checks fundamentais e teste C/mocked ADPF anteriores;
  [evidência própria](../2026-10-06-perf6-audit-34/RESULTS.md).

## Entrega / próximo passo

[perf6-r2](../../../../packages/quasar940-adrenotools/perf6-r2/README.md),
ZIP copiado para Downloads PC e `/sdcard/Download/`; hash no telefone confere.
[Manifest](package-manifest.json) gerado **antes** das sondas (`gpu_tested=false`
é snapshot de empacotamento; a validação posterior está registrada acima).

- ZIP 4.424.881 bytes, SHA256
  `ae844ac53481995de51909061fa3a759a93dea9b71986569a5a90e2dd932f203`.
- SO 18.357.072 bytes, SHA256
  `c52196d617c82a215ea05e43e58ad5ccafd24aa20862b711b14f37ead759fbde`.

ZIPs anteriores preservados; nenhuma layer/ICD/config global foi substituída.
O usuário adicionou o driverID forçado para o primeiro A/B; foi mantido no r2.
Sessões r2 PID 31052 e 31987: o novo nome está carregado, mas a corrupção
persiste. [Primeiro r2](capture/perf6-r2.png) e
[r2 com log de imagens](capture/perf6-r2-img.png). O log `img` confirma 130
imagens BC3 + uma BC1, sem substituição por RGBA no caminho observado, além
de 73 A8, 80 RGBA8, três depth e duas R16. `debug.mesa.radv.debug` recebeu
somente `img` temporariamente e voltou a vazio depois da coleta.

**REFUTED como explicação suficiente:** a seleção BC1–BC3 por nome. O bug
da sonda está corrigido, mas há outro problema no jogo. Próximo: dimensões
reais, depois bytes de upload do próprio Cuphead; [continuação](../2026-10-06-cuphead-upload-36/RESULTS.md).
Sem declaração de ausência geral de bugs ou ganho de FPS.
