# diag7-split — isolamento do batch, ainda não pronto para gameplay

Controle diagnóstico derivado de produção22 + recorderdiag3 + observerdiag5.
Não aplicar gpu-submit-report.patch do diag6. Default, com QUASAR_DIAG ligado
e pci_id73a0, limita max_cs_submission a1. QUASAR_DIAG_SINGLE_CS=0 restaura
o batch normal no mesmo binário. Não liga HANG nem adiciona wait-idle/mutex,
breadcrumbs ou retenção de shader info. Timeout/capabilities/cache intactos.
Flags RADV_DEBUG fornecidas pelo usuário são preservadas; hang_flag=1 invalida
o controle puro e exige repetir sem essa flag. O banner registra a opção
solicitada, não a identidade de GPU ainda não selecionada pelo instance.

Motivo: diag6 passou do hang anterior no Cuphead e GTA no Ludashi, e GTA
GameNative progride. HANG simultaneamente muda espera, batch/chaining, mutex,
trace/shader info. Resultado observado não isola nenhum desses efeitos.
Este controle separa apenas batch1, preservando concorrência assíncrona.
Não elimina chaining interno de IBs de um command buffer grande.

**HOST REPLAY ONLY / GPU NOT TESTED / GAME NOT TESTED**. Não há ZIP deste
controle no telefone nem mudança do diag6 que o usuário está testando.
Antes de entregar: compilar; controle com vários command buffers e waits/signals;
regressão220/AHB/memória e dependência finita; comparar SINGLE_CS=0/1 mantendo
todas as outras configurações; só então gameplay no mesmo launcher/ponto.
Se batch1 sozinho não evitar o hang, investigar separadamente wait-idle,
mutex e trace. Nunca promover esperas síncronas globais como fix sem analisar
semaphores que podem ser sinalizados por uma submissão futura do host.

```sh
python <Quasar>/quasar/scripts/verify-diag-addon.py <mesa> <fresh.json> --addon diag7-split --production-count 22
```
