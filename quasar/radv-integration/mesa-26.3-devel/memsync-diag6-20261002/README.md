# diag6-hang — GPU breadcrumbs e relatório RADV

**Diagnóstico, não fix de Cuphead.** Produção permanece0001–0022.
Aplicar recorderdiag3, progress-observerdiag5 e depois gpu-submit-report.patch.
Sem WAIT_AVAILABLE, UF0, aumento de timeout ou alteração de capabilities.

Quando o logger está habilitado, este addon liga `RADV_DEBUG=hang,noumr`
internamente. RADV passa a esperar idle depois de cada submit e grava
breadcrumbs na GPU. Ao detectar hang, seu caminho existente salva o relatório
e aborta o processo. Isso altera paralelismo/timing/FPS e pode mascarar corrida;
não usar estabilidade deste diagnóstico como prova de correção em produção.
`QUASAR_DIAG_GPU_TRACE=0` desliga somente a ativação automática; flags RADV_DEBUG
explicitamente fornecidas pelo usuário não são removidas.

Relatório: main IB decodificado/último trace ID, pipeline, SPIR-V/NIR/programa ACO,
prolog/epilog, descriptors, registradores e histórico de address bindings.
Descriptors no dump são interpretados por desc_gfx_level, não gfx_level.
Sem LLVM nesta build, o campo DISASM contém o programa ACO final, **não disassembly
do binário**. UMR/waves/PC e dmesg do kernel não estão disponíveis sem root.
Ranges de todos os BOs exigiriam allbos, não ativado porque muda residency.
Uma dependência não sinalizada ainda pode explicar o idle timeout; trace ID/pipeline
não substituem a análise de dependências nem atribuem culpa automaticamente.

`QUASAR_DIAG_SNAPSHOT_CS=1` é um controle positivo nativo: após submit completado,
salva o mesmo conjunto de artefatos com gpu_hang=0 e continua com VK_SUCCESS.
Só usado nos testes, **não configurar no jogo**. Default0 não força relatório.
O contador é atômico por processo e não altera o caminho de um hang real.

Replay22+3/112, NDK29/API34 e controles nativos no S926B PASS; 220/220,
AHB14/14, memória256MiB e seis vertex cases preservados, GTO215 estável/GPF0.
Relatório não-hang positivo validado; **hang real do jogo NOT TESTED nesta variante**.
ZIP completo `AMD_RADV_Quasar_v0.2.2_diag6.zip` no Download do telefone, hash conferido.
O usuário deve selecionar o pacote; não mudamos configuração/cache/driver selecionado.

Atualização gameplay: usuário selecionou diag6, passou do hang anterior no
Cuphead e relata GTA SA funcionando no Ludashi. Capturas STAT161,210s/83,129s
mostram progresso, sem FAULT/STALL/GTO novo; GameNative GTA também progride
por220,400s de STAT. Usuário: visual presente só no Ludashi, GTA/GameNative sem
artefato. RESOURCE_TYPE auto/cache1 versus opaque/0, também Proton/DXVK distintos;
FPS não medido. Não é estabilidade
prolongada nem fix isolado: HANG também batch1/mutex, elimina chaining entre
command buffers e mantém shader info. Relatório de hang real não exercitado.
Controle split-only preparado/replay PASS, sem build/GPU test ou ZIP novo;
ver [diag7-split](../submit-batching-20261002/README.md).

```sh
python <Quasar>/quasar/scripts/verify-diag-addon.py <mesa> <fresh.json> --addon diag6-hang --production-count 22
sh run-gpu-report-device.sh <fresh-device-dir>
python <Quasar>/quasar/scripts/verify-gpu-report-controls.py <pulled-device-dir> <fresh.json>
```

[Controles, hashes e limites](../../../../data/devices/SM-S926B/2026-10-02-gpu-report-12/RESULTS.md).
