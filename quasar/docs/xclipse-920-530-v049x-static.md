# Quasar v0.4.9X — Xclipse 920 e 530

A versão X parte da árvore usada para a versão W e acrescenta suporte experimental
para Exynos 2200 (Xclipse 920 / VOYAGER) e Exynos 1480 (Xclipse 530 / TITAN).
Os perfis 940/MAGELLAN e 540/ARIEL continuam presentes.

## Integração

- Identificação por revisão do chip, com fallback para `ro.soc.model`.
  A revisão tem prioridade quando reconhecida. O ID DRM 0x73a0 é compartilhado.
- Para a 530, o mapa TITAN/MGFX1 traduz registradores de contexto, shader e
  usuário. Para a 920, o caminho de registradores permanece sem esse mapa.
- Os dois perfis usam comandos GFX10.3 com a codificação de shaders híbrida
  GFX11 e contadores de consultas em memória. A 530 desabilita RT e a exposição
  de memória colocada, e aplica o flush completo para barreiras de profundidade.
- A 530 reutiliza provisoriamente a tabela de restauração de contexto da 540.
  Essa escolha precisa de confirmação em hardware. A topologia de cada chip
  novo permanece desconhecida nos perfis estáticos e deve vir da consulta DRM.
- O identificador do cache inclui a revisão do driver e o modelo Xclipse.

## Referência

[JimVulkan/radv-xclipse, revisão 1fb017bd6fd0509b82f08463b89b53d05409b35f](https://github.com/JimVulkan/radv-xclipse/tree/1fb017bd6fd0509b82f08463b89b53d05409b35f).
O mapa `ac_titan_kmap.h` mantém o aviso de copyright e a licença MIT da fonte.
A integração usa os caminhos existentes do Quasar para o restante do driver.

## Verificação

O build Android release ThinLTO concluiu. Os testes de identificação, mapa TITAN,
contratos de GPU, descritores, memória, layout Android e sincronização passaram
no computador. O ZIP foi aberto novamente e passou na verificação CRC. O
manifesto com SHA-256 está em `dist/xclipse-920-530-static/v049x/manifest.json`.

Não houve execução em Exynos 2200 ou 1480, teste Vulkan em GPU ou regressão em
940/540 nesta versão. O suporte permanece experimental até testar renderização,
BCn, profundidade, consultas, geometria e estabilidade em aparelhos reais.

A [revisão dos ajustes da 540](xclipse-920-530-v049x-review.md) detalha BCn, eventos, streamout, scratch, MSAA e memória.
