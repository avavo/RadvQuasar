# Próximos resultados necessários

**Próxima sessão — 15/10/2026:** [integrar o que falta do Jim, substituir BCn próprio pela lógica dele, incorporar a fonte Mesa e atualizar a base](docs/plans/2026-10-15-jim-bcn-mesa.md). A preferência do usuário para BCn passa a ser a implementação do Jim como referência principal.

1. Validar jogos/CTS e estabilidade da Paridade; comparar frame time, PSS, picos de compilação e temperatura em cenas equivalentes.
2. Validar a política de memória no S24 físico de 8 GB; as sondas desta entrega usaram SM-S926B de 12 GB.
3. Investigar BC4–BC7 nativos com endpoints e seletores variados, controles negativos, valores finitos, código e logs reproduzíveis. O bloco BC4 constante não encerra essa investigação.
4. Investigar os materiais molhados/plantas e sombras do RE2; readbacks sintéticos corretos não demonstram correção do jogo. Validar HDR BC6H em cubemap/streaming reais.
5. Capturar o status anterior à assertion Wine de apresentação e testar timing no scanout físico. AImageReader não fornece essa medição.

Concluído nesta entrega: perfil Paridade, GPU integrada, família única de quatro
filas, memória protegida pelo heap Samsung, união das 13 extensões e exportação
dos 16 BCn, com testes por hash. Min/max em BC4–BC7 permanece desabilitado.
[Perfil](quasar/radv-integration/magellan-quasar4-parity/README.md)
· [Estado](docs/current-status.md). Não há meta de FPS comprovada nesta revisão.
