# Auditoria estrutural e reorganização — 2026-10-03

## Escopo e inventário de entrada

Base local recebida: `main` em `87530a30d`, merge do colaborador, alinhada a
origin naquela atualização. Foram inventariados **133.034 caminhos rastreados**,
incluindo duas referências gitlink. Revisão estrutural de todas as áreas e
dos consumidores relevantes de docs/builds; não revisão semântica linha a
linha do kernel de terceiros inteiro.

| Área | Caminhos de entrada | Papel |
| --- | --- | --- |
| vendor | 108.334 | Fontes/inputs de terceiros e Samsung |
| data | 21.791 | Sessões, resultados e fixtures de evidência |
| archive | 1.204 | Histórico/snapshots |
| quasar | 984 | Módulo ativo + 533 arquivos de builds históricos rastreados |
| evidence | 547 | Capturas/consolidações iniciais |
| reports | 59 | Análises históricas |
| packages | 40 | Metadados/guias/fixtures legadas |
| docs | 38 | Documentação geral, antes dos novos índices |

## Problemas encontrados

1. README citava 0019 como série atual; STATUS e índice técnico repetiam
   centenas de linhas de snapshots anteriores. PORT_STATUS já conhecia o
   merge 0023, mas os demais pontos de entrada não.
2. Índices de pacotes/docs ainda instruíam testes diag1/diag2 antigos como
   próximo trabalho. Roadmaps duplicados misturavam plano e estado vigente.
3. A sessão recente do Cuphead estava só na conversa: A/B, refutações,
   configurações alteradas e visual1 ainda não tinham relatório de continuidade.
4. O código visual1 existia apenas no Mesa externo temporário; pacote local
   estava pronto, mas isso não provava instalação ou teste no jogo.
5. Capítulos de arquitetura/base histórica ficavam misturados aos resumos
   vigentes. As raízes `tests/` e `tools/` não indicavam onde estavam os testes
   e ferramentas ativos.
6. Builds antigos rastreados são consumidos por testes/manifests: mover ou
   apagar genericamente não era seguro. `.gitignore` não deixa de rastrear
   arquivos já no índice.

## Decisões e mudanças

- Resumos curtos novos em README, STATUS, ROADMAP, PORT_STATUS,
  docs/current-status e graphics/compatibilidade. PORT_STATUS liga para a
  cronologia integral arquivada; nenhuma entrada histórica foi descartada.
- **48 arquivos reposicionados fisicamente**: 45 relatos/capítulos antigos
  em `archive/documentation/`, duas referências em `docs/references/` e o
  relatório TXT em `reports/2026-09-19-radvxclipse/`. O guia antigo da série
  Mesa também foi preservado como snapshot adicional. Índices ativos limpos.
- Investigação 0.2.3 Cuphead consolidada, distinguindo narrativa recebida,
  arquivos efetivamente existentes, evidência versionada e validações pendentes.
- Addon visual1 extraído mecanicamente do código existente, sem modificar
  Mesa externo nem inserir sua instrumentação na produção. Metadados/probe
  local existentes preservados. ZIP não é publicado como binário no Git.
- Índices adicionados para docs técnicas, scripts, probes, testes, dados,
  referências, relatórios e pacotes. Nenhum caminho de código, runner, shader,
  log/readback bruto, vendor, gitlink ou fixture de build mudou.
  Em dois RESULTS históricos só os links locais foram corrigidos, sem alterar
  dados/manifest/resultados. Corrigido também o comando0022 ausente no guia.
- Verificador estrutural/links e testes host adicionados, para prevenir
  a volta de índices quebrados.

## O que não foi feito

Não apagamos capturas, SOs, ZIPs, caches ou builds; não reescrevemos Git;
não alteramos configurações/seleção de driver do aparelho; não executamos
Cuphead ou probes GPU; não integramos 0023; não fizemos correção especulativa.
Não assumimos que as categorias GPL/descriptors/ACO inteiras estejam corretas.

O link já quebrado em
`data/devices/SM-S926B/2026-09-20-radv263-clean-icd-01/RESULTS.md`
tinha um `../` a menos para o overlay Mesa; corrigida somente a navegação.
Os links do RESULTS diag3 foram apontados para os destinos reorganizados.

## Verificação desta rodada

O [auditor](../../quasar/scripts/repository-audit.py) passou, sem links locais
quebrados na navegação ou nos documentos próprios verificados. Inclui o arquivo
documental novo; não verifica URLs remotas nem anchors Markdown.
Conferidos 300 documentos próprios/1.365 links locais; navegação principal
33 documentos/265 links. [Registro consolidado](verification-20261003.json).

**51 testes host focados PASS** (45 existentes + seis do auditor).
**Replay visual1 PASS: produção22 + quatro addons, 114 caminhos idênticos**
à árvore externa, após normalizar LF/CRLF como no verificador existente.
Corrigidos durante a exportação o copyright UTF-8 e o banner já existente
`diag6-visual1`; nenhuma mudança no código externo.

Não houve build novo, execução GPU/Cuphead, validação visual ou integração
0023 nesta manutenção. A suíte Python histórica completa não foi declarada
PASS; esses testes focados não substituem a validação da milestone.

Outputs de manutenção ficam em `quasar/build-repository-maintenance-20261003-01/`,
ignorados. [Mapa e regras](../repository-layout.md).
