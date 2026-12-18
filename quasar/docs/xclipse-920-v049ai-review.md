# Xclipse 920 no Quasar v0.4.9AI

## O que já existia

O perfil experimental da 920 entrou na v0.4.9X. Ele identifica o Exynos 2200
pela revisão DRM ou pelo SoC, usa comandos GFX10.3 com codificação de shaders
GFX11 e mantém o streamout legado. Já incluía inicialização de scratch no ACO,
FP64 por software, BCn por emulação, política de residência de eventos e cache
separado por modelo. A topologia efetiva vem do DRM.

## Ajustes da AI

- Mantém `MEM_ORDERED` nos shaders da 920 e aplica cargas coerentes com DLC em
  shaders internos e de avaliação de tesselação.
- Desativa o CMASK de amostra única no caminho híbrido da 920 para evitar
  leituras pretas após fast clear. Corrige também o fallback de downconvert
  de cor quando a exportação é remapeada para 32_ABGR.
- Usa a sequência de sincronização de consultas Xclipse e desativa o modo de
  truncamento conformante de coordenadas que afeta o arredondamento de camadas.
- Insere VGT_FLUSH entre desenhos indexados de multi-draw com multiview e
  geometria NGG na 920, seguindo o caso de travamento descrito por Jim.
- Solicita buffers lineares ao gralloc para os SoCs da 920 e prefere VA baixa
  para alocações elegíveis. A alocação anterior continua como fallback de VA.

As mudanças foram comparadas com a [revisão do JimVulkan](https://github.com/JimVulkan/radv-xclipse/tree/1fb017bd6fd0509b82f08463b89b53d05409b35f).
O cache de pipelines da 920 recebe uma nova identificação.

## Limites e próximos testes

O caminho de FMASK/CMASK para MSAA medido pelo Jim ainda não foi integrado.
Ele depende de formatos de descritores e programação de registradores em
conjunto. A opção existente de FMASK permanece desativada por padrão nos
perfis Xclipse. Ray tracing, geometria, consultas e WSI também precisam de
validação em um S22 com Exynos 2200.

O build Android ARM64, a verificação ELF e o CRC do ZIP passaram. As suítes
de contrato, política de GPU, memória, layout Android e sincronização passaram
no host. Esses testes não submetem trabalho à GPU. Não houve teste físico na
920 nesta revisão. O pacote é `RADV_QUASAR_v0.4.9AI_XCLIPSE920_TEST.zip`.
