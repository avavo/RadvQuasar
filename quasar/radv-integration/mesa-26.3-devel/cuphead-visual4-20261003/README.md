# visual4 — captura bruta de textura do Cuphead

Delta diagnóstico sobre visual3. Não muda shaders, PM4 nem features de produção, e não
é um fix.

```powershell
python quasar/scripts/verify-diag-addon.py <mesa> <fresh.json> --addon visual4 --production-count 22
```

Com `state <ps>` ativo, copia uma vez, de forma limitada, a memória já mapeada da segunda
textura ligada ao passe (`qv-image-<ps>-<seq>.bin`, 2 MiB no Cuphead). A leitura foi
validada num teste nativo com imagem conhecida (524 288 pixels). Os dados do jogo
ficam privados no output ignorado.

Resultado: a textura que o passe `20ff…` amostra como RGBA8 continha blocos BC3 crus. Isso
levou à camada BCn do launcher, que ignora `vkCmdCopyBufferToImage2`; a correção final é o
[0024](../wrapper-driver-id-20261003/README.md).
[Resultados](../../../../data/devices/SM-S926B/2026-10-03-cuphead-bcn-layer-14/RESULTS.md).
