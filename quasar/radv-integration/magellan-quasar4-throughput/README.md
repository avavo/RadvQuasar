# Quasar 4 + compatibilidade: candidata de throughput

Base: o perfil `magellan-quasar4-compat`, preservando as quatro extensões
privadas ABI v1, RGB8, P010 e os limites de filtragem de 10/12 bits.

O delta `0004-boundary-drain-meta-flush.patch` muda dois defaults apenas
no Xclipse 940. O workaround de travamento passa a drenar VS/PS/CS antes
dos eventos timestamp de flush CB/DB (modo 2), em vez de depois de cada
draw/dispatch. Os flushes adicionais de CB pixel/metadata ficam nos draws
internos meta. Os caminhos normais de barreiras Vulkan, PWS e dependências
de acesso permanecem. Nenhum clock ou limite térmico é alterado.

Override para diagnóstico/retorno à política anterior:
`RADV_XCLIPSE_HANG_WA=1 RADV_XCLIPSE_CBFLUSH=all`.
O ZIP usa a política candidata sem precisar dessas variáveis. Não use
variáveis antigas que sobrescrevam os defaults ao comparar as builds.

Preparação reproduzível em uma árvore isolada já correspondente ao pai:
`python quasar/scripts/prepare-quasar4-throughput.py <mesa-source>`.
Use `--verify-only` depois da preparação. `profile.json` registra todos os
patches e hashes LF dos 138 arquivos cobertos pelo replay.

As sondas em `run-gpu-throughput-device.sh` usam timestamps de GPU, leem
pixels e guardas de memória, testam blend/order, cópias, sincronização,
geometria e scratch. A suíte stress exercita cópias/barreiras/color/depth
por 120 segundos. São testes sintéticos, sem medição de FPS de jogos e
sem certificação CTS. A aprovação e hashes do binário final ficam no
`artifact.json` do pacote, com resultados brutos em
`data/devices/SM-S926B/2026-10-12-gpu-throughput`.

O controle de frequência não faz parte deste perfil. PVRTC continua
dependendo de conversão externa integrada ao carregador da aplicação.
