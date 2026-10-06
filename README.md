# Quasar — Samsung Xclipse 940

Backend Vulkan experimental para Xclipse 940 / Exynos 2400, desenvolvido com
evidência no hardware. Não é um ICD de produção nem um driver certificado CTS.

## Estado atual — 2026-10-05

- Série consolidada: **0001–0022**, sobre Mesa `26.3.0-devel`, commit
  `e1f3f372c4a661cd0e71a0cdafc4d469d56ecf35`.
- Graphics usa **RADV + ACO**. O backend próprio NIR → XIR → Quasar é um
  caminho de compute restrito, opt-in e fail-closed; não confundir os dois.
- Regressão gráfica registrada: **220/220 contra o Quasar anterior** e
  **210/220 contra Samsung stock**, com diferenças classificadas nos relatórios.
- Diag6 permitiu progresso de gameplay nas janelas registradas no S926B,
  mas altera sincronização/timing e não é uma correção isolada de produção.
- **Milestone 0.2.3 (glitch visual do Cuphead): resolvida no driver.** A causa
  estava na camada BCn e no Wrapper dos launchers Winlator, que emulam BC1–BC3 em
  todo driver que não é o Samsung e quebram o upload do DXVK 2.x. O **0024**
  (proposto) faz o 940 reportar o driverID Samsung sob o Wrapper; BC1–BC3 ficam
  nativos, como no stock. O pacote **v0.2.3 / visual5** (0022 + 0023 + 0024)
  corrige o Cuphead no Ludashi de fábrica, sem editar o launcher.
- **0023** (proposto, workaround de hang do 940): validado em GTA SA/SM-S721B e,
  no visual5, em 6 min de Cuphead/SM-S926B sem DEVICE_LOST, sem precisar do diag6.
- **Trabalho ativo: geom8 = geom7 + 0030/0031.** Geom4–7 preservam os fixes de
  scratch, PWS, lifetime e prefetch; RDR2 rodou 18 min sem erro GPU no
  diagnóstico equivalente ao geom7. Não significa estabilidade ilimitada.
  BC4–BC7 internos agora default no 940: **540/540 casos** (276 emulados,
  264 nativos exatos Samsung), geometria 10/10. Regressão: 219/220 arquivos
  antigos iguais; só a prancha BC muda pelos seis formatos recém-suportados,
  com células nativas preservadas. RDR2 no geom8, segundo o usuário, continua
  com o mesmo visual/FPS do lt2; sondas não foram transferidas como PASS do jogo.
  [BCn](data/devices/SM-S926B/2026-10-05-bcn-0030-28/RESULTS.md).
- **FPS:** decoder BC4/BC5 otimizado com ganho na sonda; BC7 sem ganho claro.
  Esperas por draw são custo medido; candidato **perf1**, separado e
  experimental, reduz esse custo nas sondas, mas o RDR2 reproduziu ERR_GFX_STATE:
  **perf1 TESTED / FAIL, causa OPEN**. Geom8 mantém o workaround seguro.
  [Medições](data/devices/SM-S926B/2026-10-05-performance-0031-29/RESULTS.md).
  Vulkan 1.4 permanece; contrato de 227 extensões, mesh/task e CTS abertos.
- **ASTC interno experimental (0032/astc1):** portado de fonte Lee Gao, compilado
  e conferido com Arm no host. BC4/5 UNORM + BC7 2D opt-in; BC6H/SNORM em
  fallback correto. Qualidade lossy e sampling no 940 ainda não aprovados.
  [Escopo e validação](quasar/radv-integration/mesa-26.3-devel/bcn-astc-20261005/README.md).
- **Geom3 experimental criado:** ICD geom2 idêntico + camada BCn adicional
  opt-in. Estado compute 1260/1260, CPU staging 7/7; matriz final interrompida
  pela desconexão ADB, BC4–BC7 finais NOT PROVEN e jogos NOT TESTED.
  Selecionar o ZIP não ativa a camada: [guia](packages/quasar940-adrenotools/geom3/README.md).

## Comece por aqui

| Preciso de… | Documento |
| --- | --- |
| Resumo vigente | [Estado atual](docs/current-status.md) |
| 0.2.5 atual: BCn / FPS | [Geom8](packages/quasar940-adrenotools/geom8/README.md), [perf1 experimental](packages/quasar940-adrenotools/perf1/README.md), [patches 0030/0031](quasar/radv-integration/mesa-26.3-devel/bcn-decode-20261005/README.md) |
| Cuphead 0.2.3 (resolvido) | [Investigação](docs/investigations/cuphead-0.2.3/README.md) e [resultados](data/devices/SM-S926B/2026-10-03-cuphead-bcn-layer-14/RESULTS.md) |
| RDR2 Vulkan (hang mitigado; visual/FPS em validação) | [Investigação](docs/investigations/rdr2-vulkan/README.md), [0029 / janela de estabilidade](data/devices/SM-S926B/2026-10-05-rdr2-dispatch-26/RESULTS.md) |
| Marcos e cronologia preservada | [PORT_STATUS](PORT_STATUS.md) |
| Compilar / reproduzir | [Build guide](quasar/BUILDING.md) e [série Mesa](quasar/radv-integration/mesa-26.3-devel/README.md) |
| Código e ferramentas | [Módulo ativo](quasar/README.md) |
| Encontrar documentos e dados | [Índice documental](docs/README.md) e [mapa do repositório](docs/repository-layout.md) |
| Próximos marcos | [Roadmap](ROADMAP.md) |

## Organização

`quasar/` contém código, probes, scripts, testes e patches. `docs/` contém
estado vigente, arquitetura, investigações e histórico narrativo.
`data/devices/` preserva resultados por aparelho/sessão; `evidence/` mantém
capturas históricas. `packages/` versiona metadados e instruções de entrega.
`vendor/`, `references/` e `radv-xclipse` são referências externas, não código
próprio do backend. Consulte o [mapa completo](docs/repository-layout.md).

## Evidência, segurança e licença

Retorno de ioctl, compilação e criação de pipeline não provam execução GPU.
Resultados exigem completion/readback/guardas e controles no escopo alegado.
Logs privados, shaders extraídos de jogos, SOs e ZIPs de build não devem ser
publicados automaticamente. Não executar probes com jogos abertos.

Código próprio mantém a licença e atribuição existentes. Fontes Samsung,
firmware e outras referências preservam seus termos: [NOTICE](NOTICE.md),
[vendor](vendor/README.md), [inventário de licenças](source-analysis/license-inventory.md)
e [política de evidência](docs/validation-and-evidence.md).

Os [resumos anteriores](docs/history/README.md) foram preservados como
histórico, sem apagar resultados ou reescrever Git.
