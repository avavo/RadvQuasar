# visual1 — isolamento do glitch do Cuphead

Addon diagnóstico preservado em 2026-10-03 a partir da árvore externa usada
na sessão anterior. Não muda a série consolidada, não é patch 0023 e não é
correção visual. Nenhum código Mesa externo foi modificado nesta preservação.

## Ordem

Base Mesa `e1f3f372`, produção 0001–0022, depois:

1. `memsync-diag3-20261002/diagnostic-trace.patch`;
2. `memsync-diag5-20261002/progress-observer.patch`;
3. `memsync-diag6-20261002/gpu-submit-report.patch`;
4. [visual1.patch](visual1.patch).

Não empilhar diag7/diag8 ou 0023 nesse controle. Replay host:

```powershell
python quasar/scripts/verify-diag-addon.py <mesa-source> <output.json> --addon visual1 --production-count 22
```

O diff preserva sete caminhos Mesa: `quasar_diag.c` (banner), `meson.build`, `radv_device.c`,
`radv_cmd_buffer.c`, `radv_pipeline_graphics.c` e novos `radv_quasar_visual.c/.h`.
Os dois arquivos novos, quatro call sites e banner `diag6-visual1` foram extraídos mecanicamente,
sem transportar o restante do diff da árvore externa.

## Interface existente

- Desligar com `QUASAR_VISUAL=0`; só ativa com logger habilitado e arquivo aberto.
- Diretório: `QUASAR_DIAG_DIR`, senão `TMPDIR`, senão `HOME`.
- `quasar-visual-<pid>.log`: `QV_READY`, `QV_NEW`, `QV_STATS`, `QV`, `QV_CTL`, `QV_DUMP`.
- `quasar-visual.ctl`, relido até a cada 250 ms durante gravação de draws:

```text
skip <id-hexadecimal> ...
invert 0
dump <id-hexadecimal> ...
```

Controle ausente/lista vazia/invert0 não omite draws. `invert 1` omite todos
exceto IDs listados. `ps` corresponde aos primeiros oito bytes do hash do
fragment shader; é um **grupo de draws**, não identificação única de draw.
Dump retém SPIR-V/NIR/programa ACO quando disponível, não prova o estado de
cada textura nem disassembly binário. Shaders extraídos do jogo são privados.

## Limites

Compilação/empacotamento já ocorreram na sessão anterior; artefatos existem.
Nenhuma bisseção GPU ou melhora visual está registrada. Remover um efeito
pode ocultar o sintoma e romper recursos intermediários: não é solução.
IDs de shader truncados, suporte aos caminhos de draw e reload do controle
precisam de validação operacional; não anunciar essa ferramenta como validada.

[Relatório da milestone](../../../../docs/investigations/cuphead-0.2.3/README.md) ·
[pacote](../../../../packages/quasar940-adrenotools/visual1/README.md).
