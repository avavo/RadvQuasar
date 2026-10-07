# Quasar — Samsung Xclipse 940

Backend Vulkan experimental para Xclipse 940 / Exynos 2400, desenvolvido com
evidência no hardware. Não é um ICD de produção nem um driver certificado CTS.

## Estado atual — 2026-10-06

**Perfil ativo: [perf-restored](packages/quasar940-adrenotools/perf-restored/README.md).**
0001–0029 + 0033–0039: desempenho CPU/GPU/compilador/memória/ADPF recolocado
a pedido do usuário, com lifecycle corrigido. BCn/ASTC 0030–0032 e addons
upload/draw continuam retirados. 0024/ID e 0039/nome preservados; FEX/contêiner
inalterados. Replay 36/113 e build Android PASS. **Cuphead: título/tutorial
limpos capturados, pacote confirmado em maps e gameplay correto relatado**.
Rollback29 falhou. Culpado individual entre 0030–0032 e validação ampla seguem
OPEN; não há ganho de FPS comprovado. Outros pacotes abaixo são histórico.

**Candidato novo: [extensions250](packages/quasar940-adrenotools/extensions250/README.md)**,
perf-restored + 0040–0044: **250 extensões device medidas no ICD direto**
do S926B (227 pela rota Wrapper do Winlator). Sondas das 24 novas PASS na
GPU, direto e pelo Wrapper; 57 cenas com 220/220 readbacks idênticos ao
perf-restored. Jogos NOT TESTED. `RADV_XCLIPSE_DISABLE_EXTENSIONS=batch250`
volta à lista do extensions3.
[Resultados e riscos](data/devices/SM-S926B/2026-10-06-vulkan-extensions-250/RESULTS.md).

**Candidato anterior: [extensions3](packages/quasar940-adrenotools/extensions3/README.md)**,
perf-restored + 0040–0042. Três extensões novas, ICD direto 223→226,
Vulkan1.4.363 preservado; barycentric NV/KHR passa na GPU e host128/128.
Regressão gráfica executada sem aumento dos counters, mas comparação dos
readbacks/Wrapper final pendentes após desconexão ADB. Cuphead no candidato
NOT TESTED. [Triagem e requisitos reais](quasar/docs/vulkan-extension-expansion.md).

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
- **Cuphead/perf6: TESTED / FAIL visual no Winlator vanilla. Candidato desativado:
  perf6-r2 = 0001–0039.** A camada instalada escolhe BC1–BC3 pelo nome, não
  pelo ID Samsung: `Quasar MAGELLAN` não passa pelo predicado Xclipse.
  O 0039 acrescenta a identidade real Xclipse 940. A/B BC3/core: 16384 pixels
  errados → zero; 24 pares BC1–BC3 byte-exatos Samsung, counters estáveis.
  **Cuphead/r2: TESTED / FAIL visual**, mesmo com BC3 nativo confirmado no log.
  [Evidência](data/devices/SM-S926B/2026-10-06-cuphead-name-35/RESULTS.md).
  A corrupção restante é OPEN; [captura de upload](data/devices/SM-S926B/2026-10-06-cuphead-upload-36/RESULTS.md)
  registra os bytes reais; investigação interrompida a pedido do usuário.
- **perf6-r1 = 0001–0037 + 0038.** A revisão do perf6
  corrigiu concorrência/lifecycle do ADPF e restringiu o hook ao 940.
  Replay 38/114, build Android, 25 testes host e teste C de lifecycle no S926B
  PASS. Serviço ADPF simulado, sem GPU; jogos/FPS **NOT TESTED** na revisão.
  Padrões seguros mantidos: waits modo 1, CBFLUSH all, ASTC opt-in off.
  [Auditoria e limites](data/devices/SM-S926B/2026-10-06-perf6-audit-34/RESULTS.md).
- **Base validada nas sondas: geom8 = geom7 + 0030/0031.** Geom4–7 preservam os fixes de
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
  e conferido com Arm no host. Sampling nativo UNORM no 940 passou 4/4;
  transcode BC4/5/7 executou com a perda prevista. BC6H/SNORM em fallback.
  Qualidade lossy continua não aprovada; não é fix comprovado de jogo/FPS.
  [Escopo e validação](quasar/radv-integration/mesa-26.3-devel/bcn-astc-20261005/README.md).
- **Geom3 experimental criado:** ICD geom2 idêntico + camada BCn adicional
  opt-in. Estado compute 1260/1260, CPU staging 7/7; matriz final interrompida
  pela desconexão ADB, BC4–BC7 finais NOT PROVEN e jogos NOT TESTED.
  Selecionar o ZIP não ativa a camada: [guia](packages/quasar940-adrenotools/geom3/README.md).

## Comece por aqui

| Preciso de… | Documento |
| --- | --- |
| Resumo vigente | [Estado atual](docs/current-status.md) |
| Cuphead voltou a corromper / perf6-r2 | [0039 e A/B](data/devices/SM-S926B/2026-10-06-cuphead-name-35/RESULTS.md), [pacote](packages/quasar940-adrenotools/perf6-r2/README.md) |
| Perf6 revisado / perf6-r1 | [Pacote](packages/quasar940-adrenotools/perf6-r1/README.md), [0038](quasar/radv-integration/mesa-26.3-devel/adpf-lifecycle-20261006/README.md) |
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
