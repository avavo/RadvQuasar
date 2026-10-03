# visual3 — constantes do passe Cuphead

Delta diagnóstico sobre visual2. `state <ps>` inclui `QV_UBO` com até 4096
bytes por uniform buffer ligado. Usa o registro de BOs do diagnóstico já
existente, confere o winsys, endereço e tamanho, e só copia memória já mapeada.
Não cria mapeamentos nem adiciona BOs aos submits. `copied=0` indica ausência
de dados, não conteúdo zero. Snapshot CPU durante gravação, antes do submit;
não comprova sozinho o valor que a GPU leu. Não captura conteúdo de texturas.

Teste no S926B: constantes sintéticas capturadas corretamente; cinco casos
do passe com os SPIR-V privados do Cuphead passam contra oracle CPU nos
drivers Samsung e Quasar. O jogo carregou visual3 e forneceu as constantes
reais do passe. Glitch ainda OPEN.

```powershell
python quasar/scripts/verify-diag-addon.py <mesa> <fresh.json> --addon visual3 --production-count 22
```

Replay: produção22 + seis addons, 114 arquivos. O patch mantém os shaders
e a série de produção. [Resultados](../../../../data/devices/SM-S926B/2026-10-03-cuphead-visual-13/RESULTS.md).
