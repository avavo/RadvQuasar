# perf1 — A/B experimental de FPS, não novo default de produção

**Atualização 2026-10-05: RDR2 TESTED / FAIL.** O usuário reproduziu
ERR_GFX_STATE. A chamada Vulkan/causa não consta dos logs disponíveis;
não promover modo 2. [Captura e limites](../../../data/devices/SM-S926B/2026-10-05-rdr2-benchmark-geom8-perf1-30/RESULTS.md).

`AMD_RADV_Quasar_v0.2.5_perf1.zip`: apenas `meta.json` e `vulkan.quasar.so`.
Mesmo geom8/0030/0031, mais [addon de uma linha](../../../quasar/radv-integration/mesa-26.3-devel/bcn-decode-20261005/perf1-default-mode2.patch).
Seleciona modo 2 em vez de 1 quando não há override de ambiente/propriedade.
Não inclui recorder/diag6, não aumenta timeout nem reativa CP DMA prefetch.

Conserva esperas nas barreiras CB/DB, retira drenos após cada draw/dispatch.
Cinco A/Bs de 256 draws: mediana GPU 1,486→0,519 ms (~65% menos tempo), pixels
corretos, contadores sem mudança. **Não significa esse ganho de FPS em jogo**.
[Evidência e limites](../../../data/devices/SM-S926B/2026-10-05-performance-0031-29/RESULTS.md).

Regressão nativa: 276/276 BCn emulados, geometria 10/10, triângulos/imports/
AHB/memória; 219 arquivos antigos idênticos, prancha BC expandida idêntica
ao geom8. Replay 31+1 PASS; nenhum aumento nos seis contadores SGPU.

**Estabilidade de jogo NOT PROVEN.** Não promover como substituto seguro do
geom8 por causa de um teste curto. Importar/selecionar somente para comparar
o mesmo trecho do RDR2; não trocar outras configurações junto.
Manter ADB para monitorar contadores. Em engasgo repetido/timeout, parar o
jogo e voltar ao geom8, que mantém o workaround seguro modo 1.

`RADV_XCLIPSE_HANG_WA=1` restaura o comportamento do geom8; overrides existentes
podem anular o default deste pacote. Não recomendar modo 0.
