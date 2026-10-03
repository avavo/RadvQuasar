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

```powershell
python quasar/scripts/repository-audit.py --check-navigation --output quasar/build-repository-audit/audit.json
python quasar/scripts/verify-diag-addon.py <mesa-source> <output.json> --addon visual1 --production-count 22
```

O verificador padrão permanece na série 0001–0022; 0023 é proposta recebida.
Cada addon tem ordem/base própria. [Probes](../tools/README.md),
[testes](../tests/README.md), [evidência](../../docs/validation-and-evidence.md).
