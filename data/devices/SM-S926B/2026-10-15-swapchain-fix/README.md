# Regressão de import gralloc — 15/10/2026

O FauxVkTest apresentou `createSwapchainKHR: ErrorInvalidDrmFormatModifierPlaneLayoutEXT` com a v0.3.1. O probe nativo [vk-swapchain-gralloc-probe.c](../../../../quasar/tools/vk-swapchain-gralloc-probe.c) reproduziu `-1000158000` ao importar um buffer gralloc 1440×3120 sRGB, enquanto 64×64 passou.

A biblioteca corrigida `8917dc613b5d0469e763d7ccaffbdeed675de2eb1eb5aaf51ffd23fc08dd6314` passou no caso 1440×3120 e em 16 frames com zero pixels incorretos. Desabilitar a política linear na mesma biblioteca voltou a reproduzir o erro. Foram conferidos acquire/release, semáforos, fences e readback. O controle protectedMemory verificou que a consulta de uso não acrescenta bits CPU; não executou scanout protegido. Contadores de falha estáveis nas oito execuções.

[Resultados públicos](public/native-results.json) contêm apenas campos selecionados dos registros locais e hashes SHA-256 dos JSONs/logs originais. Os arquivos em `raw/` ficam locais. Os registros são anteriores à desconexão ADB; a retomada não repetiu testes sem aparelho.

**FauxVkTest com a biblioteca corrigida e compositor ainda não validados.** O ZIP foi transferido para Download após a reconexão ADB; o usuário pediu para manter a interação com o app sob seu controle. Não extrapolar esse teste de import para aprovação de toda a suíte, jogos ou CTS. [Implementação, limitações e reprodução](../../../../quasar/radv-integration/magellan-quasar4-swapchain-fix/README.md).
