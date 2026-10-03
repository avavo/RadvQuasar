# Quasar — Samsung Xclipse 940

Backend Vulkan experimental para Xclipse 940 / Exynos 2400, desenvolvido com
evidência no hardware. Não é um ICD de produção nem um driver certificado CTS.

## Estado atual — 2026-10-03

- Série consolidada: **0001–0022**, sobre Mesa `26.3.0-devel`, commit
  `e1f3f372c4a661cd0e71a0cdafc4d469d56ecf35`.
- Graphics usa **RADV + ACO**. O backend próprio NIR → XIR → Quasar é um
  caminho de compute restrito, opt-in e fail-closed; não confundir os dois.
- Regressão gráfica registrada: **220/220 contra o Quasar anterior** e
  **210/220 contra Samsung stock**, com diferenças classificadas nos relatórios.
- Diag6 permitiu progresso de gameplay nas janelas registradas no S926B,
  mas altera sincronização/timing e não é uma correção isolada de produção.
- O merge mais recente trouxe **0023 proposto**, workaround de hang validado
  pelo colaborador em GTA SA/SM-S721B. Cuphead/SM-S926B não foi validado nele.
- **Milestone 0.2.3: somente o glitch visual do Cuphead. OPEN.** A/B recentes
  documentados; `visual1` compilado/empacotado, sem teste de isolamento registrado.

## Comece por aqui

| Preciso de… | Documento |
| --- | --- |
| Resumo vigente | [Estado atual](docs/current-status.md) |
| Trabalho recente do Cuphead | [Investigação 0.2.3](docs/investigations/cuphead-0.2.3/README.md) |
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
