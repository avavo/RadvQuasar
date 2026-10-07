# v0.2.5-extensions2 — candidato de extensões

Etapa intermediária preservada. Candidato seguinte:
[extensions3](../extensions3/README.md), com alias NV barycentric adicional.
As contagens/provas abaixo pertencem ao extensions2, não são testes da build final.

**Perf-restored + 0040 + 0041**, 38 patches: 0001–0029 + 0033–0041.
Sem BCn/ASTC recentes 0030–0032 nem addons de captura. Identidade 0024/0039,
desempenho e esperas seguras preservados. Não instala Wrapper/layer externa,
não altera FEX/Wine/contêiner e não troca o driver selecionado automaticamente.

Acrescenta `VK_EXT_debug_marker` e `VK_EXT_pipeline_properties` com contratos
API executados no S926B, direto e via Wrapper, **gpu_submits=0**.
Medido: ICD **223→225**, rota Wrapper **207→209**, API **1.4.363** inalterada.
Somente dois anúncios e o feature de pipeline properties foram acrescentados;
todos os demais campos consultados ficaram iguais. O 226 informado pela UI
do usuário não foi reproduzido nesta rota: não prometer 228 na interface.

**Jogos/regressão GPU NOT TESTED neste candidato.** Perf-restored permanece
ativo e validado no escopo registrado do Cuphead. Acréscimos são de diagnóstico,
não ganho comprovado de FPS ou suporte novo a mesh/RT/BCn.
[Matriz e próximos recursos](../../../quasar/docs/vulkan-extensions.md).

Replay e pacote, da raiz do repo:

```powershell
python quasar/scripts/verify-mesa-series.py <mesa-source> <replay.json> --profile extensions2
./quasar/scripts/build-astc-package.ps1 -DriverSo <built.so> -Replay <replay.json> -Output <new-dir> -Variant extensions2
```

Não usar `--through 41`: incluiria patches retirados. O default do empacotador
continua perf-restored, e a verificação recusa composições incorretas.

ZIP entregue no Downloads do PC e Download do telefone, com bytes conferidos;
nada sobrescrito ou selecionado no launcher.
[Manifest e resultados](../../../data/devices/SM-S926B/2026-10-06-vulkan-extensions-37/RESULTS.md).
