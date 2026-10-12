# Próximos resultados necessários

1. Comparar r8/r9 na mesma cena RE2 DX11/DX12: frame time, picos de compilação, PSS e memória física, com temperatura semelhante.
2. Validar a política de budget no S24 físico de 8 GB; a revisão usou aparelho de 12 GB.
3. Capturar estado/shaders dos materiais molhados e plantas; readbacks BC4/BC7 corretos não encerram a falha. Validar BC6H em cubemap/streaming reais.
4. Capturar o status que precede a assertion Wine vkQueuePresentKHR do amigo.
5. Ampliar regressão de jogos/CTS antes de declarar conformidade.

[Perfil atual](quasar/radv-integration/magellan-940/README.md). Não há meta de 40 FPS comprovada nesta revisão.
