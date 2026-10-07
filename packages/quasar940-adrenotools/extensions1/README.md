# extensions1 — estágio intermediário reproduzível

Perf-restored + [0040 debug marker](../../../quasar/radv-integration/mesa-26.3-devel/extensions-debug-marker-20261006/README.md).
Replay 37/113 e contrato API no S926B PASS, sem submit GPU.
Não substitui o perfil ativo. Nesta rodada, o ZIP entregue é
[extensions2](../extensions2/README.md), que também contém 0041.
Depois foi criado [extensions3](../extensions3/README.md), com 0042; a
entrega final ao celular e validação de jogo estão pendentes.
`--profile extensions1` permite reproduzir/isolar 0040; não usar `--through 40`.
