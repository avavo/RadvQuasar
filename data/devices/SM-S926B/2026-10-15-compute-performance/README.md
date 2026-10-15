# Evidências — compute v0.3.6

[Medições e protocolo](public/compute-performance.json), [validação do binário final](public/native-results.json) e [tela anterior do Faux v0.3.5](public/faux-v035-baseline.json). Os originais ficam em `raw/`, ignorado pelo Git; os derivados públicos preservam seus hashes e os das bibliotecas/probes. O APK, shaders extraídos e capturas brutas não são redistribuídos.

Driver final: `ad3e5a480fe89dcd34d6dc51439c6d4a96b524e6e7a06e4e162e16826007636e`. Comparação com a v0.3.5, `61093c84743a15ea0e2bd98e99230718226f048156708ad3c6092123bd61a7c1`.

O cálculo isolado N-body com grupo 256/shared 1024 reduziu o tempo de GPU em 15,4% para 18.432 partículas e 18,0% para 36.864. São três pares com sete amostras por execução, 32 dispatches dependentes por amostra e normalização por dispatch. O grupo 128 ficou praticamente igual. A referência CPU acompanha o subconjunto de interações efetivamente lido pelo shader original. Há controles adicionais com shared=group para a simulação completa. Esses resultados não equivalem ao frame completo do Faux.

As comparações aceitas começaram sem o processo de teste do Faux, com sensor da GPU entre 42 e 48 °C, e terminaram sem processo Faux concorrente. O governador do sistema permaneceu ativo; as temperaturas após a carga também constam nos registros. Duas medições exploratórias feitas enquanto o usuário iniciava outra rodada do Faux foram excluídas. O primeiro teste OIT divergente tinha um padrão CPU incorreto, corrigido antes das validações finais. Nenhum desses registros descartados fundamenta os números publicados.

As verificações do binário final abrangem nove configurações N-body, 16 partículas de referência por repetição, todas as posições preservadas e sentinelas; oito casos OIT com cores contra CPU, listas esvaziadas, contador e sentinelas; três casos HDR; 23.068.672 pixels dos 11 casos de limpeza; oito famílias de desenho completo/com scissor; 16 frames BufferQueue GPU-only. Nenhum erro nos critérios definidos e contadores de falha estáveis. O probe de UUID confirmou a mudança de identidade de cache sem submeter trabalho à GPU.

A tela v0.3.5 fornecida pelo usuário mostrou 5% mais lento no geral, N-body pesado 17% mais lento e OIT 10% mais lento, HDR 6% mais rápido e subpasses praticamente empatados. Esses são números observados do aplicativo, sem acesso ao relatório JSON privado nem recálculo da média. Não são resultados da v0.3.6. A v0.3.6 não teve benchmark Faux executado pelo agente; app, rotação e configurações do celular não foram alterados.

[Implementação e reprodução](../../../../quasar/radv-integration/magellan-quasar4-compute-perf/README.md). A fonte Mesa completa no repositório e a migração BCn permanecem pendentes; esta versão conserva a base anterior. Jogos, CTS, scanout físico e ganho de FPS total não validados.
