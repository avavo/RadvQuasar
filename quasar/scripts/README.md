# Scripts ativos

Prefixos ordenam build, execução, coleta e análise sem mudar entrypoints.
Novos builds usam `quasar/build-*`, ignorados; não sobrescrever sessão antiga.

| Família | Papel |
| --- | --- |
| build-*.ps1 | Compilar probes/backend; [guia](../BUILDING.md) |
| run-*-device.sh / test-*-device.* | Matrizes no aparelho; não executar com jogo aberto |
| collect-* / capture-* / memsync-* | Coleta; outputs integrais podem ser privados |
| analyze-* / summarize-* | Interpretação offline; não são testes GPU |
| verify-* / compare-* | Revalidação/comparação de evidência |
| repository-audit.py | Inventário e links, sem aparelho |
| run-geometry-device.sh | Runner exploratório de dez casos do 0025; não é fail-stop após erro GPU |
| gfx11-disasm.py | Leitura parcial de dumps via tabela ACO GFX11; não oracle de ISA |

```powershell
python quasar/scripts/repository-audit.py --check-navigation --output quasar/build-repository-audit/audit.json
python quasar/scripts/verify-diag-addon.py <mesa-source> <output.json> --addon visual1 --production-count 22
```

O verificador padrão permanece na série 0001–0022; visual5 acrescenta as
propostas 0023/0024 e geom1 acrescenta 0025. Replay estendido 25/108 PASS:
[manifest](../../data/devices/SM-S926B/2026-10-04-geometry-0025-15/replay-geom1.json).
O runner de geometria continua após falhas e compara apenas 60 bytes de
`gpu_info`; não repetir a bateria no visual5 conhecido por travar, nem
executar com jogos abertos. [Limites](../radv-integration/mesa-26.3-devel/geometry-ngg-only-20261004/README.md).
Cada addon tem ordem/base própria. [Probes](../tools/README.md),
[testes](../tests/README.md), [evidência](../../docs/validation-and-evidence.md).
