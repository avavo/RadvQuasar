# Quasar v0.3.2 — correção da swapchain Samsung

**Atualização de 15/10: a v0.3.2 ainda falha no FauxVkTest.** A captura e os logs confirmam a biblioteca selecionada e o mesmo erro ao criar a swapchain. Um novo probe com BufferQueue GPU-only 1440×3120 também reproduziu a falha; o import direto testado antes não cobre esse caminho. Esta versão permanece preservada para comparação e não é uma correção completa do problema relatado.

O ZIP `Quasar-v0.3.2-swapchain.zip` foi copiado para `/sdcard/Download/` no SM-S926B. SHA-256 local/remoto conferido: `76b6f462cc3b16684aba7cdd95a79cb7f9af541e38534c21a8f0ed24483b5817`. [Entrega](device-delivery-public.json).

- [ZIP AdrenoTools](Quasar-v0.3.2-swapchain.zip)
- [Fonte alterada, série e evidências](Quasar-v0.3.2-swapchain-source-evidence.zip)
- [Hashes e verificação](package-validation.json)
- [Implementação e reprodução](../../../quasar/radv-integration/magellan-quasar4-swapchain-fix/README.md)

Corrige a alocação usada pelo import de imagens da swapchain Samsung sobre a base v0.3.1. A biblioteca `8917dc613b5d0469e763d7ccaffbdeed675de2eb1eb5aaf51ffd23fc08dd6314` passou no teste nativo 1440×3120 sRGB, com 16 frames, acquire/release, fences e zero pixels incorretos. Desabilitar o workaround reproduz o erro original `-1000158000`. Contadores de falha estáveis.

**O pacote não foi importado ou selecionado por esta entrega.** A execução no FauxVkTest fica com o usuário, que pediu para manter o app sob seu controle. Não há aprovação de toda a suíte, compositor, jogos ou CTS. As alterações Mesa/BCn em andamento não fazem parte deste binário.
