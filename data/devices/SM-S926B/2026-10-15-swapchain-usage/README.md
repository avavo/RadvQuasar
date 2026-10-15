# Swapchain BufferQueue GPU-only — 15/10/2026

O novo [probe](../../../../quasar/tools/vk-gpu-only-swapchain-probe.c) reproduz o percurso da swapchain com uso COLOR_ATTACHMENT/TRANSFER_SRC, sRGB e 1440×3120. A v0.3.2 falha em CreateSwapchainKHR, embora o import direto anterior passasse.

A v0.3.3 passou em oito frames por tamanho, 1440×3120 e 64×64, com clear de render pass, readback antes do present e aquisição pelo consumidor. Zero pixels incorretos. Desabilitar o workaround reproduz o erro. A consulta de imagem protegida mantém zero bits CPU. Contadores de falha da GPU estáveis nas quatro execuções.

[Resultados públicos](public/native-results.json) preservam campos selecionados e hashes dos registros/logs originais, mantidos em `raw/`. Os testes executam em laboratório isolado, sem controlar a interface do FauxVkTest. Validação no Faux com a v0.3.3, scanout físico, jogos e CTS continuam fora deste resultado. [Fonte e limites](../../../../quasar/radv-integration/magellan-quasar4-swapchain-usage/README.md).
