# SM-S926B — otimização do mapa de registradores, 15/10/2026

A v0.3.4 troca a busca binária da tradução de registradores por tabelas diretas, preservando todos os resultados do mapa v0.3.3. O teste de CPU passou em 332.800 comparações e mediu 9,63 vezes menos tempo nessa função isolada. Isso não é um resultado de FPS.

- [Equivalência e microbenchmark](public/register-map.json).
- [Renderização, sentinelas, apresentação e identidade dos binários](public/native-results.json).
- [Tela e logs do benchmark v0.3.3 já executado pelo usuário](public/faux-v033-baseline.json).
- [Implementação e limites](../../../../quasar/radv-integration/magellan-quasar4-cpu-map/README.md).

Os resultados derivados preservam hashes dos registros originais locais. Logs, screenshot, caminhos de sandbox e dados brutos permanecem em `raw/`, ignorado pelo Git. Nenhum teste foi iniciado pela interface do Faux. A comparação exibida de 23% mais lento pertence à v0.3.3; a v0.3.4 ainda precisa da execução pelo usuário.
