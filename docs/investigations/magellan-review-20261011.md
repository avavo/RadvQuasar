# MAGELLAN 940 — revisão ACO, memória e BCn

Revisão de 11/10/2026. Fonte ativo consolidado em [magellan-940](../../quasar/radv-integration/magellan-940/README.md). Candidato [r9](../../packages/quasar940-adrenotools/reengine-fix-r9-magellan/README.md). R8 permanece selecionada; a revisão não encerrou/abriu o RE2 nem alterou FEX, controles, gráficos ou camada BCn.

## Fonte e build

O patch único reproduziu os 121 arquivos alterados sobre a base Mesa oficial. Aplicação também passou num checkout completo novo. Build Android NDK r29 / ACO passou. SO final: 18.402.304 bytes, SHA256 `e4ac0828aef0be5477ca3149c277a1a140e79318bcd02f12961224ded68b9c27`.

Foram retirados modelos exclusivos de outras Xclipses, CHIP_TITAN, ctxinit 530 e map legado KMAP0–2. MGFX2 compartilhado manteve 49.152 offsets e 1.024 decisões de supressão byte-idênticos. A nova fachada substitui o regmap legado e o scaffold vazio. Copyright MIT dos offsets compartilhados preservado; não houve remoção de código AMD genérico só por conter números iguais a nomes de chips.

## ACO e cache

`radv_shader_nir_to_asm` agora passa por um gate concorrente da 940: três compiladores na classe física até 9 GiB, quatro acima, ajustado quando há poucos cores. O gate mantém liberação e evita deadlock por reentrância no mesmo thread. Teste Android executou 1.024 scopes em 16 threads, simulando 7 GiB físicos: limite/peak 3, tokens liberados. Essa simulação não é teste num S24 físico de 8 GB.

Profiling CPU antigo fazia leitura de relógio e atualização sincronizada em decode/submit mesmo sem interesse nas estatísticas. Agora exige `RADV_XCLIPSE_CPU_PROFILE=1`. A revisão não removeu passes ACO nem alterou a semântica do shader para obter uma compilação artificialmente mais curta. Workarounds VOPD/delay já evitavam os passes incompatíveis; adicionar outro early-return seria redundante.

Os três novos controles de CPU/budget ficam fora da identidade do cache. Cache persistente não foi apagado. O cache interno de pipelines já usa referências fracas; não foi inventado um problema de referências fortes. A concorrência do DXVK no atalho é independente do gate nativo ACO.

O cache real vkd3d coletado tem 1.775.624 bytes e 6.391 entradas, todas tipo 2. O leitor não extraiu SPIR-V standalone: não há captura dos shaders efetivamente usados pelos materiais defeituosos. É necessário obter esses shaders/estado em outra rodada para investigar seus draws.

## Memória para classe de 8 GB

O cálculo anterior podia oferecer MemAvailable separadamente a cada heap, contando o mesmo pool físico várias vezes. Agora a soma do headroom concedido é limitada a `max(MemAvailable - reserva, 0)`, respeitando tamanhos e pisos de alocações existentes. Reserva: 1 GiB na classe até 9 GiB físicos, 512 MiB acima; consulta mutex-protegida/cacheada por 500 ms. MemAvailable zero não é confundido com falha de leitura.

Os tamanhos dos heaps não encolheram. O budget informa aplicativos capazes de reduzir residência/streaming; não libera texturas arbitrariamente e não impõe um teto de RAM a Wine/FEX/Android. 10.000 estados host aleatórios, esgotamento compartilhado, zero disponível e pisos passaram. Redução de PSS/RAM na partida ainda não foi medida.

## BC6H, BC7 e máscaras reais

| Controle | Resultado e limite |
| --- | --- |
| BC1–BC3 UNORM/sRGB, seis pares | Byte-exatos ao Samsung no artefato final |
| BC4/5 exatos, signed e BC6H U/S HDR | Oito controles de fallback PASS; HDR preservado |
| BC5/BC7/BC7 sRGB, uploads/arrays/mips/copy2/views | 38 casos coincidem com decoder Arm dentro de 2/255; readbacks do final iguais aos da build inicial |
| Requisitos de imagem | 408/408 coerentes, sem reduzir heaps |
| Quatro máscaras BC4 reais, incluindo roupa/cabelo molhados | 28 readbacks de mips PASS no fallback exato |
| BC7 real, janela molhada e ripple de 32 camadas | 31 readbacks fallback PASS; ASTC coincide com Arm em 31 casos, com mips e camadas 0/15/31 |

Os 90 controles de assets usaram a build inicial `70aaeaab…fa7d4c`. A build final remove comentários obsoletos/restaura comentário upstream sem mudar código funcional; todos os 58 controles finais usam seu hash exato. Counters GPU estáveis em todas as rodadas. [Manifest e métricas](../../data/devices/SM-S926B/2026-10-11-magellan-review/validation.json).

BC4 continua R8: ASTC 4×4 tem o mesmo storage amostrado de 8 bits por texel, com perdas desnecessárias em máscaras. BC1 nativo tem 4 bits por texel; ASTC 4×4 dobraria esse storage. BC2/BC3 nativos já têm 8 bits por texel. Esses números não incluem plano original, alinhamentos, backing/temporários e não equivalem a RAM total do jogo. BC6H exige HDR; não foi transcodificado para ASTC LDR.

Na r8, o defeito de roupa molhada persistiu com BC7 ASTC desligado. Esses controles de codec não explicam os erros dependentes do ângulo, bindings, sampling ou estado dos draws. BC6H em cubemaps/streaming reais, BC5 UNORM com view SNORM, plantas e sombras continuam abertos. Não declarar os materiais corrigidos.

## GPUinfo e publicação

[Relatório 52457](https://vulkan.gpuinfo.org/displayreport.php?id=52457) publicado e confirmado por lookup e página: Quasar Xclipse 940 MAGELLAN, Vulkan 1.4.363, 250 extensões. Coletor próprio consulta ICD diretamente sem criar device/submeter comandos. Report não mede WSI/present nem perfis/CTS. Schema segue o protocolo do [VulkanCapsViewer 4.13](https://github.com/SaschaWillems/VulkanCapsViewer/tree/4.13); não se identifica como o aplicativo oficial.

[Normalização registrada](../../data/devices/SM-S926B/2026-10-11-magellan-review/gpuinfo-normalization.json): strings de versão derivadas dos valores consultados, nomes das chaves Android/subgroup e header version real. Nenhuma capacidade foi acrescentada. Serial ADB e dumps privados não integram o report público. O primeiro acesso urllib teve 403; curl no endpoint oficial respondeu normalmente e aceitou o upload.

## Pendências na partida

FPS/frame time, PSS e estabilidade r8 × r9 na mesma cena, com temperatura comparável; S24 físico de 8 GB; materiais e sombras; status/log antes da assertion Wine vkQueuePresentKHR do amigo. Nenhum ganho de FPS ou economia de gigabytes é atribuído a esta revisão sem essa medição.
