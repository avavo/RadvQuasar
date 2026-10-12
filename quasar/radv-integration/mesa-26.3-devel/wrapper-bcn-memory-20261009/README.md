# 0046 — consulta de memória do BCn antigo do Winlator

Candidato sobre `extensions250-r1` (0045). A consulta maintenance4 usada pelo
vkd3d 2.8 chega ao ICD com BC4–BC7, mas a camada antiga do Winlator só traduz
`vkCreateImage`: cria RGBA8/SNORM ou RGBA16F, com STORAGE e sem MUTABLE_FORMAT.
O aplicativo recebe requisitos de uma imagem menor que a criada. No RE2 DX12,
`CreatePlacedResource` recusava heap de 16.777.216 bytes para recurso que, com
seu offset, exigia 17.498.112 bytes.

O 0046 traduz **a consulta antecipada**, reproduzindo o formato, uso e flags da
camada antiga. Atua somente com Xclipse 940, Wrapper detectado pelo 0045,
ID Samsung, `ENABLE_BCN_COMPUTE` ligado e `DISABLE_BCN_COMPUTE` desligado.
`RADV_XCLIPSE_BCN_MEMORY_COMPAT=0` desativa o contorno. Não muda os uploads,
BC1–BC3, emulação interna ou identidade do driver. É compatibilidade com essa
camada externa; não é suporte nativo BC4–BC7 nem correção universal de camadas.

[Evidência](../../../../data/devices/SM-S926B/2026-10-09-re2-dx12-39/RESULTS.md):
408/408 consultas core/KHR iguais à imagem criada usando a biblioteca original,
incluindo mipmaps, listas de formatos, arrays, volumes, SNORM e sRGB.
408/408 também no controle com ambas as emulações externas desligadas.
Não houve submissão GPU nesses testes de memória.

Pacote [extensions250-r2](../../../../packages/quasar940-adrenotools/extensions250-r2/README.md)
contém apenas o ICD e metadados. A camada original foi restaurada. O erro do heap
não reapareceu; o congelamento posterior persistiu com o driver sozinho.
Com present_wait desligado e TSO do FEX ligado, o jogo chegou ao menu e o usuário
confirmou o funcionamento. **Abertura recorrente NOT PROVEN**; o contorno de
memória não deve ser apresentado como solução isolada do congelamento.
