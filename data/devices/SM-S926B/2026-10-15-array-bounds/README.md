# Evidências — limites de arrays v0.3.7

[Comparação de desempenho](public/compute-performance.json), [validação do binário final](public/native-results.json) e [memória compartilhada/identidade do compilador](public/compiler-layout.json). Os originais ficam em `raw/`, ignorado pelo Git; os derivados preservam seus hashes e os dos drivers/probes. Capturas privadas, APK e shaders extraídos não são redistribuídos.

Driver final: `889b1e439b69b3ac57f09bfae729c73d135c97f4be19ba935b92a96ac7e15c2d`. Baseline v0.3.6: `ad3e5a480fe89dcd34d6dc51439c6d4a96b524e6e7a06e4e162e16826007636e`.

No N-body pesado isolado, as medianas de três execuções passaram de 10,245869 para 9,109819 ms: redução de 11,1%. Cada execução tem um aquecimento e sete amostras de oito dispatches com barreiras, normalizadas por dispatch. As 42 amostras medidas registraram clock e limite `800000`. O governador permaneceu ativo; não houve ajuste de frequência. A comparação foi feita depois de o usuário confirmar o aparelho parado. Todas as rodadas exploratórias anteriores e uma execução em frequência diferente foram excluídas da alegação de desempenho.

A mudança resolve cópias bit-exatas do índice antes da análise de limites. No N-body, a alocação compilada passa de 16 KiB para 2 KiB no grupo 128 e 4 KiB no grupo 256. O limite declarado shared=1024 continua o mesmo. A referência CPU acompanha o subconjunto de interações efetivamente executado pelo shader original. Os controles com shared=group verificam a simulação completa.

Passaram 17 registros do binário final, incluindo 20 novos casos de arrays (230.400 valores de 32 bits), nove configurações N-body, oito casos OIT, três HDR, 11 casos de limpeza, oito famílias de desenho completo/com scissor, 16 frames GPU-only e consulta do UUID do cache. Foram conferidos os critérios de valores/pixels, sentinelas, posições preservadas, listas esvaziadas e contador OIT. Contadores de falha permaneceram estáveis. Os registros antigos do compilador servem apenas para comparar a alocação determinística; não são usados para comparar seus tempos de execução.

As verificações de correção podem ocorrer com outros processos Android presentes. Somente as seis execuções identificadas como `idle-*`, após a confirmação de repouso e com clocks registrados iguais, formam a comparação de desempenho publicada.

[Implementação e reprodução](../../../../quasar/radv-integration/magellan-quasar4-array-bounds/README.md). O novo cache tem UUID diferente, impedindo reutilizar os shaders antigos. Faux v0.3.7, jogos, CTS, scanout físico, ganho de FPS total e comparação completa contra o Jim continuam pendentes. O aplicativo e as configurações do celular não foram alterados.
