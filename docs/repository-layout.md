# Mapa e regras do repositório

Reorganização de 2026-10-03. Um local para cada tipo de informação; código,
dados brutos e histórico não são intercambiáveis.

```text
Quasar/
├── README.md / STATUS.md / ROADMAP.md   entradas curtas, sem cronologia duplicada
├── PORT_STATUS.md                     índice de marcos → cronologia arquivada
├── quasar/                            implementação e ferramentas ativas
│   ├── src/ + include/ + compat/       backend compute / interfaces
│   ├── radv-integration/               overlays, série e addons Mesa
│   ├── tools/                          probes e programas Vulkan/SGPU
│   ├── scripts/                        build, coleta, análise e verificadores
│   ├── tests/                          unidades, shaders e auditorias de evidência
│   └── docs/                           contratos técnicos e auditorias do módulo
├── docs/
│   ├── current-status.md               resumo vigente único
│   ├── architecture/                  índice da arquitetura histórica
│   ├── investigations/                investigações por objetivo/milestone
│   ├── history/                       índice do arquivo, sem relatos antigos
│   ├── references/                    comparações e mapas de engenharia
│   └── maintenance/                   auditorias estruturais e decisões
├── data/devices/<modelo>/<sessão>/     RESULTS + evidência por execução
├── evidence/                          capturas e consolidações iniciais
├── reports/                           análises históricas/importadas
├── source-analysis/                   inventário/licenças/referências Samsung
├── isa/                               especificação parcial e evidência ISA
├── packages/                          metadados e guias de entrega
├── references/ + radv-xclipse          snapshots / referências upstream
├── vendor/                            inputs externos, com licenças próprias
├── artifacts/                         PDFs históricos do plano
└── archive/                           snapshots, builds e documentation/
```

## Onde colocar material novo

- Uma investigação ganha uma pasta descritiva em `docs/investigations/` e
  links para sessões em `data/devices/`. Não criar outro “STATUS atual”.
- Um teste real ganha `data/devices/<modelo>/<data>-<experimento>-<rodada>/`
  com `RESULTS.md`, controles e limites; dados integrais privados não entram
  no Git automaticamente. Código do probe continua no módulo ativo.
- Patches numerados ficam na série Mesa; addons diagnósticos são separados.
  Receber um patch proposto não o torna produção nem muda um ZIP existente.
- Novos outputs usam `quasar/build-<experimento>-<data>-<rodada>/`, ignorado,
  ou diretório temporário explícito. Nunca reutilizar/sobrescrever evidência.
- Não mover automaticamente `vendor/`, gitlinks ou caches upstream: isso
  altera proveniência, licenças ou dependências e exige revisão própria.

## Caminhos preservados por compatibilidade

Há **533 arquivos já rastreados em `quasar/build-*`** no inventário de entrada.
Alguns são fixtures lidas por testes de evidência e manifests históricos.
Ficam no lugar nesta rodada, com proibição de novos outputs rastreados.
Migrá-los exige mapa de caminhos + atualização de consumidores + prova dos
bytes; renomeá-los como uma limpeza genérica quebraria auditorias.

Também foram mantidos `tests/` e `tools/` da raiz como entradas de orientação;
os executáveis/testes ativos ficam em `quasar/`. Dados em `data/`, `evidence/`,
`archive/` têm proveniências distintas e não foram fundidos/deduplicados.

Os relatos antigos saíram da árvore ativa para `archive/documentation/`,
organizados em arquitetura, status, módulo, timeline, roadmaps, pacotes e
investigações. `docs/history/` e `docs/architecture/` mantêm só índices.
Graphics/compatibilidade/PORT_STATUS agora são resumos com links para suas
versões integrais antigas. Referências estáticas ficam em `docs/references/`.
O relatório TXT de setembro saiu da raiz para `reports/2026-09-19-radvxclipse/`.
Links foram rebaseados; texto histórico de comandos/nomes/hashes preservado.

## Verificação

```powershell
python quasar/scripts/repository-audit.py --check-navigation --output quasar/build-repository-audit/audit.json
```

O relatório inventaria todos os caminhos rastreados e valida links locais
de navegação. Também lista links quebrados de documentos históricos, sem
apagar dados nem fabricar destinos. Não consulta rede nem roda GPU.
Veja [auditoria e limites](maintenance/2026-10-03-repository-audit.md).
