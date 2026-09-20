# Quasar roadmap

Atualizado em 2026-09-20. O projeto avança por evidência no S926B, não por
quantidade de código. O status vigente está em [docs/current-status.md](docs/current-status.md).

| Fase | Estado | Critério de saída |
| --- | --- | --- |
| 0. Identidade, kernel e UAPI | concluída no alvo | device/chip rev/família e ABI versionados |
| 1. BO, mmap, VA e BO-list | concluída no subconjunto | lifecycle e teardown no S926B |
| 2. IB, CS, fence e readback | concluída no subconjunto | efeito GPU, WAIT_CS, guards e controles |
| 3. Relocations e pipeline | concluída no subconjunto | programa/descriptor relocáveis e objeto CPU reutilizável |
| 4. Mesa NIR → XIR → emitter | concluída no subconjunto | kernels explicitamente aceitos executam no alvo |
| 5. Sessão/rebind | concluída no subconjunto | programa e BO de dados trocados somente pós-fence |
| 6. Fronteira RADV | concluída no subconjunto | NIR Quasar instalado como binary/config RADV, sem ACO |
| 7. Primeiro Vulkan Compute | concluída no subconjunto | app Vulkan real: dois SSBOs, 64 lanes, readback +1 |
| 8a. Config/ABI/workgroup/cache genéricos | concluída no subconjunto | config derivada, gate com motivo nomeado, 1–1024 lanes em X, cache sem contaminação |
| 8b. Mesa 26.3.0 + alocador de registradores | concluída no subconjunto | ICD 26.3-devel validado no S926B; RA virtual→VGPR com lifetimes; `v1` fixo removido; `8×8×1` X/Y empacotados |
| 8c. Backend sequencial + pressão de registradores | concluída no subconjunto | frontend e encoder emitem instrução a instrução; allocator usado por kernels reais (4 VGPRs, 2 loads, 3 recursos) no S926B, com ACO como controle |
| 8d. ALU inteira com encoding medido | concluída no subconjunto | VOP2 mais VOP1 not e VOPC/VCC select validados no S926B contra ACO; mul VOP3 continua fora |
| 8e. TGID.x e fechamento P5 | concluída no subconjunto | TGID.x em s3, grid de 8 workgroups, bindings esparsos e matriz final; limites restantes fail-closed |
| 9a. Primeiro triângulo | próximo | primeiro vertex/fragment pipeline com saída observável no Xclipse 940 |
| 9b. Graphics e WSI | futuro | pipeline gráfico, texturas/depth/blending e apresentação Android |

## Concluído em 2026-09-20 (P5)

- Base RADV atualizada para o snapshot oficial Mesa `26.3.0-devel`
  `e1f3f372c4a661cd0e71a0cdafc4d469d56ecf35` — a tag 26.3.0 ainda não existe
  no upstream — com o delta Xclipse+Quasar materializado como patch
  reproduzível de 88 arquivos, reconstruído em worktree limpo (832/832) e
  validado no S926B: matriz `pass=9 unsupported=3 fail=0`, controle ACO no
  mesmo ICD, cache bidirecional medido, e a mudança de RSRC1 bit 30
  (`MEM_ORDERED`) do ACO documentada com validação no aparelho.
- Alocador de registradores virtual→VGPR com lifetimes, reuso, reservas
  explícitas e `spill=UNSUPPORTED`; papel fixo `v1=address` removido
  (`xirp_ra_unit=PASS positives=8 negatives=2 address_fixed_v1=0`).
- `8×8×1` passou no aparelho: o Xclipse 940 entrega X/Y empacotados em `v0`
  (`RSRC2=0x00000806`), extração com opcodes lidos do binário ACO executado
  na peça; `config=derived num_vgprs=2`, 64/64 corretos, guardas intactas.

## Concluído em 2026-09-20 (manhã, base Mesa 26.2.1)

- `ac_shader_config` derivado do programa emitido, do layout do RADV e de
  constantes de perfil nomeadas, com regressão que reproduz as palavras
  lançadas e prova no aparelho de que shaders distintos geram configurações
  distintas.
- Gate ABI expresso uma vez, com motivo nomeado por recusa, mais verificação
  cruzada entre o que o RADV conclui do NIR e o que o emissor de fato lê.
- Eixo de workgroup em X generalizado de 1 a 1024 invocações, validado lane a
  lane no aparelho.
- Chave de cache com identidade do backend; as duas direções da contaminação
  ACO↔Quasar medidas, não inferidas.

## Concluído em 2026-09-20 (P6)

- Frontend NIR e encoder reescritos de pipeline de forma fixa para emissão
  instrução a instrução; esperas (`lgkmcnt`/`vmcnt`) derivadas em vez de
  colocadas à mão, com equivalência golden preservada.
- Allocator de registradores usado por kernels reais no S926B: 3 e 4 VGPRs
  derivados, 2 loads, até 4 adds, 3 recursos, 4 valores vivos.
- `v_add_nc_u32` registrador+registrador e slot 2 de descriptor executados.
- Tabela completa de aceitação/rejeição do NIR em
  [quasar/docs/nir-acceptance.md](quasar/docs/nir-acceptance.md).

## Estado do compute antes de Graphics

A [matriz consolidada](quasar/docs/compute-matrix.md) é a autoridade sobre o
que está `PROVEN`, `IMPLEMENTED / NOT PROVEN`, `NOT TESTED` e `UNSUPPORTED`.

Resumo honesto: o compute deixou de ser o bloqueador para shaders **escalares
lineares** (ALU inteira completa, allocator até 10 VGPRs provados, 3 SSBOs,
workgroup X/Y-empacotado, TGID.x, multi-workgroup, cache, fail-closed). Ele
**continua** sendo o bloqueador para qualquer shader com **controle de fluxo**,
que é UNSUPPORTED — e CFG não é só `if`/`loop`: o allocator precisa deixar de
calcular live range sobre índice linear e passar a calcular sobre grafo.

Isso é relevante para a decisão de iniciar Graphics: um vertex/fragment shader
mínimo pode caber no subconjunto linear, mas qualquer shader real vai bater em
CFG. Começar Graphics antes de CFG é uma escolha defensável para provar o
caminho de pipeline, não um sinal de que o compilador está pronto.

## Prioridade imediata

1. **CFG (blocos, branch, phi, loop).** Maior item isolado pendente do compute
   e pré-requisito para shaders reais em qualquer estágio, não só compute.
2. **P6: primeiro triângulo.** Preservar as matrizes compute como regressão e
   abrir o caminho vertex/fragment mínimo. Pode andar em paralelo com CFG desde
   que o shader do triângulo caiba no subconjunto linear.
2. **P7: pipeline gráfico.** Estado de rasterização e ligação dos estágios.
3. **P8: texturas, depth e blending.**
4. **P9: WSI Android.**
5. **P10: CTS focado e aplicações reais.**

Backlog compute explicitamente não fechado: mul VOP3, constantes não varridas,
TGID.y/z, UBO/dynamic descriptors/arrays, CFG, LDS/barriers, atomics e
images/samplers. Esses itens não devem ser esquecidos, mas não prolongam P5:
o backend os recusa com segurança e o relatório final distingue
`UNSUPPORTED` de `NOT TESTED`.

## Gates

- S926B é a autoridade para registradores, ISA, descritores e sincronização.
- Xclipse 920 é referência arquitetural, não configuração 940 pronta.
- CPU signal não conta como GPU completion.
- Um teste host não promove capability de hardware.
- Binding 1, dois recursos e address arithmetic por VGPR estão provados apenas
  para as formas descritas no relatório atual.
- Uma configuração que executa não prova que seus bits sejam necessários: o
  ACO roda o mesmo shader com `MEM_ORDERED=1` e `RSRC3=0`, e o Quasar com
  `MEM_ORDERED=0` e `RSRC3=0x80000030`. Ambas acertam.
- UNSUPPORTED nunca é contado como PASS. A matriz de dispositivo reporta os
  três estados separadamente e falha se um caso que deveria ser recusado
  instalar.
- “RADV funcional” significa aqui o slice compute exato; não implica cobertura
  geral Vulkan, CTS, graphics ou WSI.
