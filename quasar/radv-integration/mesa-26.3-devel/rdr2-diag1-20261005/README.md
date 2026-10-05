# Addons RDR2 sobre geom2

Base imutável Mesa `e1f3f372` + série/propostas 0001–0025. Não aplicar
estes addons à série 0019 por coincidência do nome do recorder histórico.

Ordem:

1. `../memsync-diag3-20261002/diagnostic-trace.patch` — recorder original.
2. `recorder-base.patch` — identifica corretamente baseline 0025 (rdr2-diag1).
3. `winsys-available-ab.patch` — guard WAIT_AVAILABLE, não wait de conclusão
   (rdr2-diag2); controles PASS, hang do jogo permanece.
4. `first-timeout-capture.patch` — prefixos de IB limitados + checkpoint no
   primeiro aumento de GTO + gravação de BPMD disponível (rdr2-diag3).

Composição reproduzível: `verify-diag-addon.py --addon rdr2-diag3
--production-count 25`, 117 arquivos comparados byte a byte normalizados LF.
Restaurar os addons em ordem inversa antes do próximo build de produção.

[Diag1](../../../../packages/quasar940-adrenotools/rdr2-diag1/README.md) ·
[Diag2](../../../../packages/quasar940-adrenotools/rdr2-diag2/README.md) ·
[Diag3 e limites](../../../../packages/quasar940-adrenotools/rdr2-diag3/README.md) ·
[Resultados](../../../../data/devices/SM-S926B/2026-10-05-rdr2-diag3-capture-22/RESULTS.md).

Nenhum desses resultados demonstra correção do hang no RDR2. O crescimento
de scratch/lifetime via `vk-stall-probe grow` está suspenso após reboot sem
resultado. Não ativar diag6 ou forçar outro hang para validar o recorder.
