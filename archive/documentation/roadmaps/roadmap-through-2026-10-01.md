# Quasar roadmap

> Documento histórico preservado na reorganização de 2026-10-03.
> Para o estado vigente, consultar [estado atual](../../../docs/current-status.md).

Atualizado em 2026-10-01. O projeto avança por evidência no aparelho, não por
quantidade de código: SM-S926B até P6.9, SM-S721B (mesmo SoC Exynos 2400) de
P6.9c em diante; série gráfica e 0017/0018 também validados no S926B em 2026-10-01.
O status vigente está em [docs/current-status.md](../../../docs/current-status.md).

Rodada 0019/diag2: fix de descriptor pool PROVEN no S926B (BCn crash CPU,
40 readbacks/256 MiB extras, 220/220 versus 0018); **não fecha P7.2/jogos**.
Cuphead diag1 continua FAIL com timeout GPU e artefato constante. Leak/causa
física OPEN; próximo é teste do ZIP diag2 enviado, mesmas opções Ludashi.
[Evidência e pendências](../../../data/devices/SM-S926B/2026-10-01-cuphead-pool-06/RESULTS.md).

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
| 9a. Primeiro triângulo | concluída no S721B e no S926B (P6.9c–f) | pixels corretos e determinísticos; cor idêntica ao stock |
| 9b. Nível 1 — graphics contra o stock | concluída no S721B e no S926B (P7.0) | 210/220 resultados de 57 cenas idênticos ao driver Samsung |
| 9c. Nível 2 — WSI e aplicações | concluída no S721B (P7.1/P7.1b) | DX9–DX12, Vulkan e OpenGL (Zink) na tela no GameNative |
| 9d. Jogos e compatibilidade | em andamento; P7.2 OPEN, p71e x86 confirmado no S721B | TF e compute-image padrão, gameplay estável com 0018 no S926B, Winlator separado, CTS focado |

## Concluído em 2026-09-27..30 (P6.9c–P7.1b, SM-S721B)

- **Variabilidade do triângulo resolvida:** o bloco Samsung `CVC_*` (dwords de
  contexto `0xdd..0xe3`, binning com `ALLOW_SKIP_BIN`) não era inicializado e
  herdava o estado do cliente anterior. 143/143 triângulos corretos com o fix.
- **Heap:** overflow de 689 dwords do preâmbulo gráfico desde P6.3, causa dos
  crashes de CPU nas matrizes compute.
- **Cor:** export 4×f32 sem empacotar; cor idêntica ao stock em qualquer
  shader. Os bits 20+21 de P6.5 eram coincidência.
- **Nível 1:** bateria `vk-scenes` (57 cenas), 69/220 → 210/220 idênticos ao
  stock; nove bugs corrigidos.
- **Nível 2:** heap GTT `DEVICE_LOCAL` para a WSI; DX9–DX12/Vulkan/OpenGL na
  tela no GameNative; `textureCompressionBC` honesto.
- **Auditoria de layout de registradores** contra o header do kernel do 940:
  o chip é híbrido por registro.

Detalhe em [PORT_STATUS.md](../../../status/PORT_STATUS.md); série de patches em
[quasar/radv-integration/mesa-26.3-devel/](../../../quasar/radv-integration/mesa-26.3-devel/README.md).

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
  [quasar/docs/nir-acceptance.md](../../../quasar/docs/nir-acceptance.md).

## Estado do compute antes de Graphics

A [matriz consolidada](../../../quasar/docs/compute-matrix.md) é a autoridade sobre o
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

> Histórico. A hipótese de primitive export/ABI desta seção estava errada: o
> triângulo falhava pelo bloco Samsung `CVC_*` não inicializado (P6.9c).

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

[Relatório P6.2](../../../data/devices/SM-S926B/2026-09-22-p62-graphics-capture-01/RESULTS.md)

## Medido em 2026-09-21 (P6 graphics, diagnóstico)

> Histórico. A leitura de imagem por descritor foi corrigida em P6.6 (formato
> do descritor por `desc_gfx_level`); a falha do triângulo era o bloco `CVC_*`
> (P6.9c).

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
[quasar/docs/graphics-evidence.md](../../../quasar/docs/graphics-evidence.md).

Compute não foi tocado: as mudanças ficaram no harness de diagnóstico.

## Prioridade imediata (2026-10-01)

Driver gráfico (RADV + ACO, série 0001–0018):

0018 fecha um bug nativo de import FD GPU 32-bit (13 PASS/1 SKIP;
220/220 contra 0017, 210/220 stock; ABI/P6/AHB intactos). GTA SA continua
FAIL no 0018 com descriptorBuffer=1 e =0 efetivo. Prioridade de jogo:
auto × opaque mantendo 0018/off; não é fix de gameplay comprovado.
[Resultados atuais](../../../data/devices/SM-S926B/2026-10-01-gta-import-va32-03/RESULTS.md).

1. **Transform feedback:** reproducer P7.2 captura/counter/query falha no
   S926B; capturar stock/Quasar e corrigir a fronteira MGFX, sem trocar todos
   os gates por GFX11 por hipótese.
2. **Compute image padrão:** quatro casos OOB/null passam com wave64 exigida,
   falham no padrão; isolar configuração/ISA, sem force-wave64 global.
3. **DXVK/Wrapper 64-bit:** identificar versões, exercitar os caminhos ainda
   apenas anunciados e Nível 2 no S926B; Winlator separado, CTS focado.
4. **Regenerar o patch 0014** (cabeçalho de hunk errado) a partir da árvore de
   build do colaborador.
5. Avaliar `RADV_XCLIPSE_RSRC4GS=11` com A/B do Nível 1 e matriz compute.

32 bits/WoW64 e sua lentidão de memória importada estão **adiados por pedido
do usuário**, exceto o fix p71e solicitado depois: **integrado no 0017**,
política FD/AHB/opaque e transferências GPU provadas no S926B, RMILAYOUT
preservado, 220/220 contra 0016. O PR #4 confirmou TestD3D x86 55–60 fps em
auto com p71e original no S721B (Proton 10 ARM64EC / DXVK 2.7.1): ganho
atribuído ao fix portado. Fonte original agora disponível como referência.
Tentativa posterior de GTA SA com 0017/r2 no S926B foi executada: Proton
10 ARM64EC-2 / DXVK 2.7.1 GPLAsync mostra imagem 3D, depois congela.
DXVK info confirma device loss em dois lançamentos; Samsung capturado
continua após reset D3D9. Present/BadImplementation aparece nos dois.
Depois, 0018 corrigiu o import nativo 32-bit; o jogo foi retestado com
descriptor buffers efetivamente desligados e também falhou. Próximo A/B:
auto × opaque separadamente. Sem fix de gameplay nem FPS estável.
[Diagnóstico GTA SA](../../../data/devices/SM-S926B/2026-10-01-gta-sa-dxvk-info-02/RESULTS.md).
[Revisão e pendências](../../../quasar/docs/p71e-source-review-20261001.md).
[Fix p71f](../../../data/devices/SM-S926B/2026-10-01-p71f-memory-fix-01/RESULTS.md).
O P7.2 não alterou o ICD nem expandiu o compiler; preservou
210/220 contra stock, 220/220 entre ICD anterior e 0016, ABI/P6 e triângulo.
[Auditoria P7.2](../../../quasar/docs/dxvk-compatibility.md).

Feito em 2026-10-01: confirmação de toda a série no SM-S926B, a partir de um
build só do repositório, e patch 0016 (`RMILAYOUT` por padrão, desfaz a
regressão do 0007). Ver
[data/devices/SM-S926B/2026-10-01-p71b-confirm-01/](../../../data/devices/SM-S926B/2026-10-01-p71b-confirm-01/RESULTS.md).

O backend Quasar (NIR → XIR, opt-in `RADV_QUASAR_INSTALL=1`) é separado do
caminho gráfico, que usa ACO. Seu backlog continua:

1. **Store condicional.** O mais barato do que sobrou de controle de fluxo:
   precisa de máscara de execução (`v_cmp`, `s_and_saveexec_b64`, restaurar
   `exec`), e o allocator **não** muda porque a execução continua linear. É
   encoding a medir neste aparelho, pelo mesmo método já usado para a ALU.
2. **Laço de contagem variável.** Precisa de branch para trás e de live range
   sobre grafo — dentro de um laço, um valor definido depois de um uso ainda
   está vivo na iteração seguinte, o que um índice linear não expressa. É o
   item que realmente exige reescrever a análise de tempo de vida.

Itens antigos desta lista que saíram: "primitive export/ABI gráfica" (a
hipótese de 2026-09-21/22 estava errada — o bloqueio era o bloco `CVC_*` não
inicializado, §0t de
[graphics-evidence.md](../../../quasar/docs/graphics-evidence.md)) e as fases P7–P9
(pipeline gráfico, texturas/depth/blending, WSI), concluídas no S721B como
Nível 1 e Nível 2.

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
Juno/960) — está em [quasar/docs/xclipse-naming.md](../../../quasar/docs/xclipse-naming.md). Detalhe da
investigação em [quasar/docs/graphics-evidence.md](../../../quasar/docs/graphics-evidence.md) §0b–§0i.

## Gates

- O aparelho é a autoridade para registradores, ISA, descritores e
  sincronização: S926B e S721B (mesmo SoC `s5e9945`). Um resultado medido só
  em um deles é registrado com o nome do aparelho até ser confirmado no outro.
- O header do kernel do 940 (`gc_10_4_0_*_m2.h`) é a fonte de layout: o chip é
  híbrido por registro e por campo. Antes de trocar um layout por `gfx_level`/
  `desc_gfx_level`, consultar `quasar/docs/register-layout-audit-20260927/field-layout.tsv`.
- O driver Samsung stock, pelo mesmo binário de teste, é o controle positivo;
  "igual ao stock byte a byte" é o critério do Nível 1.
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
- O caminho gráfico funcional é RADV + ACO com a série 0001–0016 nos dois
  aparelhos, mais os deltas de memória 0017/0018 validados no S926B, medidos pelo
  Nível 1 (57 cenas contra o stock) e pelo Nível 2 (aplicações no GameNative);
  não implica conformidade CTS. O backend Quasar segue restrito ao slice
  compute exato.
