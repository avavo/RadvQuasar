# Quasar 4 Throughput 4 — CPU e backend ADPF

Importe **Quasar-v0.2.6-quasar4-throughput4-AdrenoTools.zip** e selecione
**Quasar 4 Throughput 4**. O ZIP AdrenoTools contém meta.json e
vulkan.quasar.so na raiz. Não exige recompilar Wrapper, Wine ou VKD3D.

O delta evita remapeamento para diagnóstico, inspeção de estado e até 16
chamadas snprintf ao emitir o estado de saída do fragment shader quando
o log do driver está desligado. A versão anterior suprimia as mensagens,
mas ainda montava esse texto. Não muda instruções do shader, formatos,
barreiras, packets emitidos ou precisão. O caminho de diagnóstico permanece
disponível com RADV_XCLIPSE_LOG=2.

O loader ADPF aceita uma libcrypto já carregada somente se o símbolo
legado exigido por sqlite existir e dladdr identificar exatamente a
biblioteca de /system. Bibliotecas estrangeiras ou de origem não comprovada
continuam recusadas. Mantém RTLD_LOCAL e NODELETE, referências pertencentes
ao backend, fechamento após sessões/worker e nenhuma exportação GLOBAL.
Falhas agora identificam a etapa em vez de imprimir só uma mensagem genérica.
O fallback continua específico do ambiente Android, sem garantia do NDK.

A Throughput 3 foi observada no Ghost, mas o log real registrou ADPF
indisponível e não houve ganho adicional de FPS comprovado. Os testes
isolados anteriores não reproduziam integralmente esse carregamento.
**ADPF ativo no jogo e melhora de FPS/frametime desta revisão ainda não
estão comprovados.** A otimização evita trabalho de CPU; não garante resolver
as quedas ao mover a câmera, streaming, compilação ou restrição térmica.

As quatro extensões privadas ABI v1 e as correções RGB8/P010 permanecem.
BC5/BC7 convertidos para ASTC têm falhas de fidelidade herdadas. Não declara
correção das texturas do Ghost ou dos materiais do RE2. PVRTC permanece
externo. Não força clocks, prioridade, limites térmicos ou resolução.

Mantém a identidade de shaders/cache da Throughput 2/3. Isso só é válido
para este delta de CPU/backend com codegen de shaders inalterado; mudanças
futuras de compilador ou shader precisam de nova identidade. Não apaga caches.

Validação do binário final: draw/blend com readback e guardas, sync/cópias,
dispatch chain, host streaming, geometria/tessellation/scratch, imagens,
RGB8, P010, operações de formatos, ABI QUASAR e rota Wrapper. Contadores
GPU estáveis nas sondas. Dez casos de loader, ciclo de vida concorrente e
sessão ADPF real em processo isolado. Não repete CTS, comparação de todas
as 21 classes ALU ou stress de 120 s: shaders e sincronização são herdados.
Os resultados efetivamente concluídos e limites ficam em artifact.json.

Quasar4-throughput4-source.zip inclui patches, perfis, SDK, fontes Quasar,
sondas, scripts, resultados e licenças. Base Mesa 26.3-devel
e1f3f372c4a661cd0e71a0cdafc4d469d56ecf35. O último patch é o delta da revisão.
