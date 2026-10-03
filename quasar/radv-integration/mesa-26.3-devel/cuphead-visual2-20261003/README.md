# visual2 — estado do passe suspeito do Cuphead

Delta diagnóstico sobre produção 0001–0022 + diag3 + diag5 + diag6 + visual1.
Não aplica 0023, não muda shaders/PM4/features de produção e não é um fix.

```powershell
python quasar/scripts/verify-diag-addon.py <mesa> <fresh.json> --addon visual2 --production-count 22
```

O `dump <ps>` preserva também os bytes de código em `.bin`. A nova linha
`state <ps> ...` captura uma vez por shader listado e por recarga de controle:

```text
skip
invert 0
dump <ps>
state <ps>
```

`QV_STATE` aponta para `qv-state-<ps>-<sequence>.txt`: shader/VA/wave, alvo,
viewport/scissor, estado de cor/blend e palavras dos descriptors ligados.
Limites: 128 bindings/set, oito elementos/binding, 128 bytes/descriptor.
Não copia conteúdo de buffers/texturas GPU; não espera GPU nem executa draws
adicionais. Estado é fotografado durante gravação, não durante execução GPU.
Arrays maiores e descriptor heaps não são integralmente capturados.

Snapshots/SPIR-V/NIR/ACO/binários do jogo são privados no output ignorado.
Arquivo de controle vazio/`skip` vazio/`invert 0` mantém todos os draws.
Omissão pode congelar intermediários: persistência do glitch nesse frame
não refuta o shader omitido. A bisseção visual1 demonstrou esse limite.

[Investigação](../../../../docs/investigations/cuphead-0.2.3/README.md).
