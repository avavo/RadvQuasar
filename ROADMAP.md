# Quasar roadmap

Atualizado em 2026-09-22. O projeto avança por evidência no S926B, não por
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
| 8e. TGID.x e matriz consolidada | concluída no subconjunto | TGID.x em s3, grid de 8 workgroups, bindings esparsos e matriz consolidada; limites restantes fail-closed |
| 8f. Constantes varridas e CFG achatado | concluída no subconjunto | 16 constantes de add medidas e executadas; `if`/`else`, `if` aninhado e laço de contagem constante passam; store condicional e laço variável seguem UNSUPPORTED com motivo |
| 9a. Primeiro triângulo | em diagnóstico; stock PASS, Quasar FAIL | primeiro vertex/fragment pipeline com pixels corretos no Xclipse 940 |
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

Resumo honesto, revisado depois de medir: o compute deixou de ser o bloqueador
para shaders escalares (ALU inteira completa, constantes varridas, allocator
até 10 VGPRs, 3 SSBOs, workgroup X/Y-empacotado, TGID.x, multi-workgroup,
cache, fail-closed) **e** para o controle de fluxo que o NIR achata — `if`/`else`,
`if` aninhado e laços de contagem constante chegam como um bloco e passam.

Uma versão anterior deste documento afirmava que controle de fluxo bloqueava
"qualquer shader real". Isso estava errado: o NIR do RADV resolve a maior parte
antes do backend. Ficam duas formas, bem menores:

- **store condicional** — precisa de máscara de execução; encoding a medir, o
  allocator não muda;
- **laço de contagem variável** — precisa de branch para trás e live range
  sobre grafo.

Isso muda a leitura sobre iniciar Graphics: um vertex/fragment shader simples
provavelmente cabe no subconjunto atual, que é mais largo do que se pensava.

## Medido em 2026-09-22 (P6.2, controle stock e captura)

O mesmo harness pelo driver Samsung stock é um controle positivo completo:
`fs_invocations=1152`, 1152 pixels vermelhos, 2944 pretos, `wrong=0`, guardas
intactas. Um hook por `LD_PRELOAD` capturou cinco IBs e os BOs de shader stock
sem root. Isso substitui tentativa e erro de registradores por comparação real.

O shader stock usa primitive export direto sem LDS; ACO/Quasar usa NGG
genérico com LDS e outra ABI. Quatro palavras físicas foram igualadas ao stock
no build experimental, inclusive o swizzle de cor `4KB_R_X`, mas o Quasar
continuou em `clip_primitives=1 fs_invocations=0` em seis repetições. Uma
rodada isolada chegou a 312 fragmentos sem pixels e não se repetiu, portanto é
`NOT PROVEN`. Os deltas Mesa não causais não foram integrados.

[Relatório P6.2](data/devices/SM-S926B/2026-09-22-p62-graphics-capture-01/RESULTS.md)

## Medido em 2026-09-21 (P6 graphics, diagnóstico)

O primeiro triângulo não falhava por estado de pipeline: falhava porque **o
acesso a imagens por descritor retorna zeros neste aparelho**, com o RADV/ACO
padrão. O ACO falha igual, então não é o compilador Quasar.

Isolado sobre a mesma alocação, no mesmo command buffer e na mesma fila: a CPU
escreve e relê a imagem; um `VkBuffer` ligado à mesma `VkDeviceMemory` é copiado
pela GPU e volta certo (`black_pixels=4096`); a mesma memória, comprovadamente
cheia, lida pelo caminho de imagem volta `nonzero_bytes=0`. Só o tipo de
descritor muda entre os dois últimos.

Descartados por medição, não por argumento: swizzle/tiling, endereço, metadata
de tiling no kernel, formato de descritor (`DESCGFX` 10 e 11) e `ITERATE_256`.
A restrição do DPU Samsung via gralloc é real e está documentada, mas não
explica os zeros — com `tiling=optimal` o metadata é aplicado e o resultado é o
mesmo. A tabela completa está em
[quasar/docs/graphics-evidence.md](quasar/docs/graphics-evidence.md).

Compute não foi tocado: as mudanças ficaram no harness de diagnóstico.

## Prioridade imediata

1. **Store condicional.** O mais barato do que sobrou de controle de fluxo:
   precisa de máscara de execução (`v_cmp`, `s_and_saveexec_b64`, restaurar
   `exec`), e o allocator **não** muda porque a execução continua linear. É
   encoding a medir neste aparelho, pelo mesmo método já usado para a ALU.
2. **Laço de contagem variável.** Precisa de branch para trás e de live range
   sobre grafo — dentro de um laço, um valor definido depois de um uso ainda
   está vivo na iteração seguinte, o que um índice linear não expressa. É o
   item que realmente exige reescrever a análise de tempo de vida.
3. **Primitive export/ABI gráfica.** O bloqueio real, medido em 2026-09-21/22: o
   triângulo chega ao clipper (`vs_invocations=3 clip_invocations=1`) e o
   rasterizador normalmente não gera fragmentos com o ACO. A captura stock já
   fechou o dump de IB e mostrou primitive export direto sem LDS, contra NGG
   genérico com LDS e ABI distinta no Quasar. Não é o acesso a imagem,
   CLEAR_STATE, NGG culling, DCC/fast-clear nem os quatro estados físicos já
   igualados. A próxima análise deve partir dessa ABI/shader, não de novos
   chutes de registrador. Evidência completa em
   [quasar/docs/graphics-evidence.md](quasar/docs/graphics-evidence.md).
4. **P7: pipeline gráfico.** Estado de rasterização e ligação dos estágios.
5. **P8: texturas, depth e blending.**
6. **P9: WSI Android.**
7. **P10: CTS focado e aplicações reais.**

Backlog compute explicitamente não fechado: mul VOP3, constantes no add
escalar (PUSH) e nas demais operações, TGID.y/z, UBO/dynamic descriptors/
arrays, store condicional, laço de contagem variável, LDS/barriers, atomics e
images/samplers. O backend os recusa com segurança, e a matriz distingue
`UNSUPPORTED` (motivo técnico registrado) de `NOT TESTED` (não medido).

## Magellan: identidade própria para o Xclipse 940

Lendo o overlay herdado para investigar `fs_invocations=0`, apareceu um remap de registradores
(`CHIP_TITAN`/`ac_titan_regmap.h`) nunca conectado ao caminho de emissão por-draw — só ao
preâmbulo persistente. Corrigida a fiação, mas o gate que ativa esse remap é
`xclipse_model == AC_XCLIPSE_530`: a tabela foi medida num Xclipse 530 (Exynos 1480), um SoC
diferente do nosso, e nunca ativou em nenhum teste deste projeto no S926B. Aplicá-la ao 940 por
analogia seria a mesma extrapolação entre chips que as regras deste projeto já proíbem para o 920.

Criado **Magellan** como nome e identidade próprios do projeto para o Xclipse 940/Exynos 2400/S926B
— `CHIP_MAGELLAN`, `ac_magellan_regmap.h` — separado de Titan (530) e do uso de Van Gogh como
stand-in de família para o 920. A tabela de Magellan é identidade (todo dword mapeia para si mesmo)
até existir medição real neste aparelho, e nada hoje atribui `info->family = CHIP_MAGELLAN`: o
mecanismo que de fato roda no 940 por padrão é o gate `RADV_XCLIPSE_MGFX2` recuperado do próprio
overlay (§0i), que mantém `family == CHIP_VANGOGH` de propósito. `CHIP_MAGELLAN` fica disponível
para o que um dia precisar de identidade própria de verdade, sem mudar nada do que já roda.

A nomenclatura completa do projeto para todos os chips Xclipse conhecidos até agora — incluindo
Titan (530), Voyager (920) e os reservados sem detecção (Ariel/540, Triton/550, Galileo/950,
Juno/960) — está em [quasar/docs/xclipse-naming.md](quasar/docs/xclipse-naming.md). Detalhe da
investigação em [quasar/docs/graphics-evidence.md](quasar/docs/graphics-evidence.md) §0b–§0i.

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
