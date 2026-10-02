# diag4 — A/B do user fence GFX no 940

Addon experimental, **fora da série de produção 0001–0019**. Mesa 26.3.0-devel `e1f3f372`.
Não é fix confirmado de Cuphead/GTA e não modifica timeouts, PM4/shaders ou features.

Ordem de aplicação UF1:

1. Produção 0001–0019.
2. `../memsync-diag3-20261002/diagnostic-trace.patch`.
3. `../memsync-diag3-20261002/avail-ab.patch` (JimVulkan `56c6729`, WAIT_AVAILABLE).
4. [`observe-reset.patch`](observe-reset.patch): consulta reset durante STALL + versão UF1.

UF0 acrescenta [`no-gfx-user-fence.patch`](no-gfx-user-fence.patch): versão UF0 e omissão de
FENCE somente no GFX do `AC_XCLIPSE_940`, PCI 0x73a0. Compute mantém user fence.
Motivação SOURCE: JimVulkan `a541db3` usa a omissão por padrão no Xclipse. O kernel inclui
esse BO na validação/GART; o bind é condicional, não um flush obrigatório em cada submit.
Nenhum outro cache/default do JimVulkan foi portado. Atribuição MIT preservada no addon avail.

Replay da árvore real:

```powershell
python quasar/scripts/verify-diag-addon.py <mesa-source> <fresh-output.json> --addon diag4-uf1
python quasar/scripts/verify-diag-addon.py <mesa-source> <fresh-output.json> --addon diag4-uf0
```

Esperado: UF1 **19 + 3 addons / 110 arquivos**, UF0 **19 + 4 / 110 arquivos**. O checkout
externo deve corresponder à variante selecionada. Build no mesmo diretório Meson/NDK r29
API34 da rodada diag3; copiar e strippar cada SO antes de aplicar o delta seguinte.
ELF AArch64; dependências iguais ao 0019. Biblioteca/ZIP de diagnóstico nunca substitui a
produção automaticamente.

`STALL_CTX` registra `ctx`, `seq`, `reset_query`, `errno` e `flags`. Flags só são interpretáveis
com retorno zero. As consultas não mudam retorno dos submits. O recorder ainda cria snapshots
privados de syncobjs; instrumentação não é custo zero. No UF0, observação GFX usa WAIT_CS,
portanto o custo de telemetria pode ser diferente do UF1.

Controle nativo:

```sh
sh run-diag4-controls-device.sh <fresh-dir>
```

Diretório novo: `vk-stall-probe`, `stall.comp.spv`, os dois scripts de controle/regressão;
subpastas `uf1/uf0` com respectivos `vulkan.quasar.so`, `vk-image-memory-probe`,
`fstri.vert.spv`, `tex.frag.spv`. Probes gráficos/SPVs e referência 0019 já instalados nas
localizações do runner diag3. Não rodar junto de Cuphead/GTA; nenhum jogo é fechado pelo script.

[Resultados medidos e hashes](../../../../data/devices/SM-S926B/2026-10-02-cuphead-memsync-08/RESULTS.md):
ambos 220/220 cenas = 0019, triângulo 3/3, AHB 14/14, imports/image-memory/dep controls PASS;
GTO 108→108; STALL_CTX retorna zero sem reset no controle saudável. Depois, **Cuphead UF0
TESTED / FAIL**: GTO +25, RESET sem GUILTY nas consultas. UF1/GTA ainda NOT TESTED.
Sem user fence GFX não é fix suficiente; produção permanece inalterada.
