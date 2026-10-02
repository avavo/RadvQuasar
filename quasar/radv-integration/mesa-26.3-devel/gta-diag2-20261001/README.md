# diag2 — 0019 + registro da primeira falha

Addon separado sobre Mesa `e1f3f372` + **0001–0019**, não um patch 0020.
O recorder é o do [diag1](../gta-diag1-20261001/README.md); a única diferença
do addon é a identidade `READY version=diag2 baseline=0019`.
O fix funcional vem do 0019, não do logger. Timeouts e regras de sucesso
não mudam. Ring de 256 eventos, stderr/logcat, ligado por padrão;
`QUASAR_DIAG=0` desliga. Não usar a build diagnóstica para comparar FPS.

```sh
git apply --check <series>/gta-diag2-20261001/diagnostic-trace.patch
git apply <series>/gta-diag2-20261001/diagnostic-trace.patch
python <Quasar>/quasar/scripts/verify-diag-addon.py <mesa> <fresh.json> --addon diag2
ninja -C <build> src/amd/vulkan/libvulkan_radeon.so
```

Replay **19+1/107 PASS**, compilação/link e parser PASS. O binário diag2
**não teve execução GPU nesta rodada**: o usuário retomou o teste do jogo
e não rodamos probes concorrentes. Resultados GPU do 0019 puro não promovem
automaticamente o addon. Não alegar gameplay corrigido.

`verify-diag-addon.py` sem `--addon` mantém o replay histórico diag1/18+1.
O verificador normal é somente para produção sem addon. O cache externo
Mesa/build desta máquina termina em diag2; os outputs 0019 puro e diag1
continuam separados. Antes de produção, verificar diag2, reverter **somente**
esse addon com `git apply -R`, verificar 19/102 e recompilar; não resetar.

No Ludashi importar e selecionar **Quasar-v0.1.9-diag2**, mantendo o runtime,
auto/BCn=3 e demais opções. Após falha, com ADB:
`./quasar/scripts/collect-gta-diag.ps1 -Package com.ludashi.benchmark -Label cuphead-diag2-20261001-01`.
O coletor não fecha o jogo nem limpa logs; integrais locais privados.
[Pacote](../../../../packages/quasar940-adrenotools/0019-diag2/README.md) ·
[evidência](../../../../data/devices/SM-S926B/2026-10-01-cuphead-pool-06/RESULTS.md).
