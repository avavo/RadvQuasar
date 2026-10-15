# Quasar v0.3.3 — uso AHB da swapchain Samsung

[Quasar-v0.3.3-swapchain.zip](Quasar-v0.3.3-swapchain.zip) enviado para Download no SM-S926B, com SHA-256 local/remoto conferido: `a3f042f4dc419db0cf3b461c2b29e8f9c26304c5bd8fdac28589631b800d9de1`. [Registro da entrega](device-delivery-public.json).

A v0.3.2 ainda falhava no Faux porque o percurso real consultava `VkAndroidHardwareBufferUsageANDROID`. Esta versão completa a política linear nessa consulta. O probe de swapchain GPU-only 1440×3120 sRGB passou em oito frames com zero pixels incorretos e aquisição pelo consumidor. A v0.3.2 e o controle com a correção desligada reproduzem o erro original. A consulta protegida mantém zero bits CPU; contadores de falha estáveis.

**Observação posterior, 15/10:** o usuário executou o Faux com esta versão. A tela mostrou 51 verificações contra 48 do sistema, duas cenas mais rápidas, três mais lentas e média exibida de 23% mais lento. A captura e a leitura dos logs foram somente leitura; o agente não operou a interface. O JSON privado do relatório não estava acessível, portanto a média não foi recalculada. [Evidência da observação](../../../data/devices/SM-S926B/2026-10-15-cpu-map/public/faux-v033-baseline.json). Isso não certifica jogos ou CTS. A migração Mesa/BCn não participa deste binário.

A [v0.3.4](../quasar4-cpu-map-20261015/README.md) acrescenta uma otimização de CPU e preserva esta correção. O perfil e o arquivo de fonte da v0.3.3 permanecem congelados no estado da entrega original, anterior à execução pelo usuário.

- [Fonte alterada, série e evidências](Quasar-v0.3.3-swapchain-source-evidence.zip)
- [Hashes e verificações](package-validation.json)
- [Implementação e limites](../../../quasar/radv-integration/magellan-quasar4-swapchain-usage/README.md)

Biblioteca SHA-256: `046e44e5abe7abd2580e50a25235c70ad16685bd677ac8db11daf37fd03728a6`.
