# 0022 — formatos dos descriptors de vertex prolog

Base obrigatória Mesa `26.3.0-devel`, `e1f3f372c4a661cd0e71a0cdafc4d469d56ecf35`,
mais 0001–0021. Duas alterações, sem knobs ou mudanças de timeout:

- `radv_CmdSetVertexInputEXT`: tabela de formatos por `desc_gfx_level`.
- `radv_pipeline_init_vertex_input_state`: mesma tabela para input estático
  consumido por prolog, incluindo graphics pipeline library (GPL).

No 940, `gfx_level=GFX10_3` descreve outros blocos, mas o descriptor/core shader
é GFX11. O formato de imagem já usa essa distinção desde 0004; os caminhos
acima ainda usavam a tabela anterior. Não foi copiado encoding do 920/530.

Controle no SM-S926B/Android16, sem root: Samsung passa static/GPL/dynamic;
0021 passa static, mas GPL e dynamic retornam frame preto (16.384 pixels errados).
Corrigir só o caminho dynamic faz dynamic passar, deixando GPL FAIL. Corrigir
ambos faz seis casos passarem, com 1 e 512 draws, wrong=0/guards=0.
Regressão 220/220 idêntica a 0019, triângulo/imports/AHB/memória preservados,
GTO214/GPF0 estáveis. Replay 22 patches/104 arquivos PASS.

**PROVEN nativamente para os casos cobertos. Cuphead0022 TESTED / FAIL** no
teste posterior: SO correto, fences GFX presas, DEVICE_LOST, GTO214→215/GPF0.
GTA0022 NOT TESTED. Nenhum controle nativo desta rodada reproduziu timeout. O log anterior do
Cuphead habilita GPL, mas habilitar extensão não comprova seu uso nem a causa
do hang. Não declarar corrupção do jogo ou estabilidade resolvida.

[Resultados, controles e limites](../../../../data/devices/SM-S926B/2026-10-02-vertex-prolog-11/RESULTS.md).
