# Cuphead visual3

> **Substituído (2026-10-03).** Diagnóstico da bisseção do Cuphead, já concluída. A correção está no [visual5](../visual5/README.md). Mantido como registro do instrumento.

Pacote diagnóstico: `AMD_RADV_Quasar_v0.2.3_visual3.zip`, com somente
`meta.json` e `vulkan.quasar.so` na raiz. Produção0001–0022 + diag6 + visual3.
Carregamento confirmado no Cuphead/S926B. Não é uma correção visual.

Captura estado, descriptors, shaders e uniforms já mapeados. O controle
`skip` vazio / `invert 0` mantém os draws. Dados privados ficam nos outputs
ignorados; não publicar shaders nem conteúdo de memória do jogo.

[Addon e limites](../../../quasar/radv-integration/mesa-26.3-devel/cuphead-visual3-20261003/README.md).
