# Quasar 4 Throughput 2 — candidata de shaders

Pai: `magellan-quasar4-throughput`, com as quatro extensões privadas,
RGB8/P010/filtragem corrigida e políticas boundary drain/meta flush.

O último delta muda apenas o default dos hints de agendamento `s_delay_alu`
que o ACO já implementa para a ISA GFX11 usada no Xclipse 940. O driver
preserva wave64 em PS/CS, geometria wave32, VOPD desligado, sem CP DMA prefetch.
Não altera precisão, resolução, limites térmicos ou instruções matemáticas.
`RADV_XCLIPSE_DELAY_ALU=0` permite comparar a política de compilação antiga.

Um identificador de política é incluído no UUID do cache apenas na 940.
Assim, entradas compiladas com o default antigo não mascaram a mudança,
inclusive se `RADV_BUILD_ID_OVERRIDE` estiver fixado na build. Caches
anteriores não são apagados. A primeira abertura pode recompilar shaders.

As sondas de 21 classes FP32/i32 renderizam um alvo RGBA8, com fingerprints,
comparação byte a byte e guardas de readback. Cinco execuções runtime deram
imagens idênticas entre default, ALU delay e PS32. PS32 foi rejeitado por
regressão de tempo; compute wave32 não foi usado. Os ganhos runtime de ALU
delay foram pequenos e dependem do shader. São tempos de GPU sintéticos,
sem comprovação de aumento adicional de FPS do Ghost.

`prepare-quasar4-throughput2.py` faz replay do pai antes de produzir o delta
e registra hashes dos 138 arquivos cobertos. Validação do binário final e
seus limites ficam no pacote separado e em
`data/devices/SM-S926B/2026-10-12-shader-throughput`.
