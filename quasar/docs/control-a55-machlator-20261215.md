# Control no A55 com Machlator — 15/12/2026

O log `machlator_20261215_124214.log` confirma SM-A556E, Xclipse 530 TITAN,
Quasar AH carregado como HAL Vulkan e apresentação a cerca de 30 FPS. As imagens
mostram artefatos nos olhos e contornos. A origem ainda não está confirmada.

## Evidências

- O Machlator usa BC3, BC4, BC5, BC6H e BC7. O log de uso de formatos não
  comprova que os pixels resultantes estejam corretos.
- O Machlator registra dez avisos de view do formato Vulkan 58
  (`A2R10G10B10_UNORM_PACK32`) sobre uma imagem 37 (`R8G8B8A8_UNORM`).
  A mensagem informa que usa o formato original quando a view não está na lista.
  A validade da reinterpretação depende dos flags da imagem e da compatibilidade
  da view. O aviso vem do Machlator e precisa de inspeção nessa camada.
- O upscaler temporal MetalFX está ativo de 768×432 para 960×540. O log
  registra zero encodes de interpolação nas janelas amostradas.
- A compilação de pipelines do Machlator terminou com 324 draws omitidos ao
  longo da execução. O registro não identifica esses draws como os olhos.
- O decodificador BCn compartilhado passou no teste CPU contra as rotinas Mesa,
  com 300.000 blocos BPTC aleatórios e todos os pares de endpoints RGTC.
  Isso não valida a execução dos shaders ou a amostragem na GPU 530.

## Próxima comparação

Desative MetalFX no jogo e mantenha a resolução de renderização em 960×540.
Repita a cena e compare os olhos e contornos. Se o problema persistir, compare
com ray tracing desligado em uma execução separada. Guarde os logs completos
e confirme o ICD carregado em cada execução. Para investigar a view 37→58,
é necessário capturar os flags e a lista de formatos da imagem no Machlator.
