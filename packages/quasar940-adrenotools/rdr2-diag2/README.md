# RDR2 diag2 — A/B de materialização no winsys

Base: [rdr2-diag1](../rdr2-diag1/README.md), geom2 + recorder.
**Candidato diagnóstico, não correção comprovada do ERR_GFX_STATE.**

A captura do diag1 registrou CS 9037 pendente, GTO=1→2 e timeout de
`ac_drm_syncobj_wait_materialized`, seguido de `VK_ERROR_DEVICE_LOST`.
Esse guard espera conclusão, embora sua finalidade seja garantir que o
fence exista antes de exportar sync_file. São condições diferentes.

Este A/B altera **somente esse guard do winsys** para timeline wait no
ponto zero com `WAIT_FOR_SUBMIT | WAIT_AVAILABLE`. Preserva os 5 segundos
e recusa export sem fence. Provider sem timeline wait ou kernel que rejeita
a operação com EINVAL/EOPNOTSUPP retorna ao guard anterior. O guard do
runtime Vulkan não muda. Variante mais estreita do experimento histórico
[diag3-avail / JimVulkan 56c6729](../../../quasar/radv-integration/mesa-26.3-devel/memsync-diag3-20261002/README.md).

**Teste no jogo: não resolveu o hang.** A janela GFX não apareceu segundo
o usuário, mas os timeouts da GPU e ciclos de 1–0 FPS continuaram.
[Controles e resultado negativo](../../../data/devices/SM-S926B/2026-10-05-rdr2-sync-ab-21/RESULTS.md).
Não selecionar como versão estável só por evitar a janela de erro.

Não altera shaders, PM4, queues, heaps, flushes ou o workaround 0023.
Não ignora erro de export/submit nem transforma GPU reset em sucesso.
Um timeout real da GPU permanece falha, mesmo se a mensagem do jogo mudar.
Nenhum resultado do Cuphead histórico é transferido ao RDR2.

Banner: `READY version=diag3-queueavail baseline=0025`.
Manter Vulkan e as mesmas configurações; repetir o mesmo gameplay.
Avaliar GTO/GPF, primeira falha e conclusão dos submits, não apenas duração.
Não usar `RADV_DEBUG=hang`/diag6 durante este A/B.

Replay:

```powershell
python quasar/scripts/verify-diag-addon.py <mesa-source> <fresh-report.json> --addon rdr2-diag2 --production-count 25
```
