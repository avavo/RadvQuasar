# NIR +0x12345678 — literal uint32 validado na GPU

Mesmo binário Android SHA256
`3DBDB56FB0F5C5432AB5F08ADF8F1C858973309B4C535B51A4A8E4E91FF3CCEF`,
mesmos recursos/IB/API; única alteração experimental: shader `add-305419896.spv`.

Oito casos passaram, quatro NIR e quatro legado:

- `13579bdf + 12345678 = 258bf257`;
- `2468ace0 + 12345678 = 369d0358`;
- wrap `ffffffff + 12345678 = 12345677`;
- sem dispatch: `cafedead`, nenhuma palavra modificada.

NIR real dumpado no S926B; IR/programa iguais ao legado antes da mesma
relocação. Não foram carregados programas nativos de captura Samsung.
CS/WAIT raw=0 errno=0, fence=1 em todos; seis positivos com uma palavra
modificada e guards intactos; dois controles com zero modificações.
Todas as consultas antes/depois: hangs/reset/flags/fault_count=0.
Logcat antes/depois disponível, sem matches da busca por faults/hangs/resets
GPU. dmesg negado (exit 1), não prova ausência global absoluta de faults.

Reprodução: use `scripts/test-nir-device.ps1` com o mesmo binário e
`data/devices/SM-S926B/2026-09-07-nir-01/host-tests-02/add-305419896.spv`,
escolhendo novos diretórios de relatório e remoto. Comando exato da execução,
UTC, retorno e hash estão em `run.json`; entradas/hashes em `inputs.json`.

[Relatório integrado e limitações](../2026-09-08-nir-gpu-01/RESULTS.md).
