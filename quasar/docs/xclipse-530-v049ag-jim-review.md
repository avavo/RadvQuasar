# Xclipse 530 — comparação com JimVulkan e candidata AG

A comparação usou a revisão `1fb017bd6fd0509b82f08463b89b53d05409b35f` de
[JimVulkan/radv-xclipse](https://github.com/JimVulkan/radv-xclipse/tree/1fb017bd6fd0509b82f08463b89b53d05409b35f).

O Jim habilita DLC em leituras coerentes ou voláteis de shaders internos e de
avaliação de tesselação na arquitetura híbrida. Na AG, o Quasar aplica essa
política à 530 com ISA GFX11. A alteração mantém o comportamento dos shaders
comuns e das demais GPUs. A identidade de cache da 530 foi atualizada.

O log do Control com AF confirmou o ICD da 530 e a criação da swapchain. Há
seis falhas de consulta de informações gralloc e avisos de formato de view no
Machlator. O probe de apresentação registrou brilho acima de zero. A origem da
tela sem vídeo segue sem confirmação. As mensagens de gralloc e os avisos do
Machlator exigem investigação própria se o problema continuar.

O build ARM64 e a integridade do ZIP AG foram verificados no host. O teste de
vídeo no A55 continua pendente.
