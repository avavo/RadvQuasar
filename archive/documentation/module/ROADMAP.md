# Roadmap do módulo Quasar

> Histórico arquivado em 2026-10-03; [estado vigente](../../../docs/current-status.md).

Atualizado em 2026-10-01. O caminho gráfico (RADV + ACO) está na seção
"Graphics" abaixo; o resto deste documento é o backend Quasar de compute.

## Concluído no subconjunto atual

- memória/VM, lifecycle de BO, IB/CS, fence e readback;
- relocations, descriptors, pipeline persistente e rebind pós-fence;
- Mesa NIR → XIR → emitter restrito;
- fronteira de NIR emprestado validada no host e no S926B;
- build Android Mesa 26.2.1/RADV com NDK r29 e overlay Quasar;
- primeiro dispatch Vulkan completo: RADV instalou código Quasar, submeteu e
  confirmou dois SSBOs, 64 lanes, resultado exato e guardas intactas;
- recusa fail-closed sem ACO para shader fora do subconjunto e regressão do
  caminho ACO normal;
- base atualizada para o snapshot oficial Mesa `26.3.0-devel` `e1f3f372`
  (patch materializado, ICD de worktree limpo validado no S926B);
- alocador de registradores virtual→VGPR (lifetimes, reuso, spill
  UNSUPPORTED) e remoção do papel fixo `v1=address`;
- `8×8×1` no S926B: IDs locais X/Y empacotados em `v0` (`RSRC2=0x00000806`),
  extração com opcodes lidos do binário ACO da peça;
- config derivada, gate com motivo nomeado, cache com identidade do backend e
  contaminação ACO↔Quasar medida nas duas direções;
- **P6:** frontend e encoder passaram de forma fixa para emissão instrução a
  instrução, com esperas derivadas e equivalência golden preservada; o
  allocator passou a ser usado por kernels reais no S926B — 3 e 4 VGPRs
  derivados, 2 loads, 4 adds, 3 recursos, 4 valores vivos, saída idêntica à
  do ACO no mesmo ICD;
- `v_add_nc_u32` registrador+registrador e slot 2 de descriptor (`s[8:11]`)
  executados pela primeira vez.
- **Fechamento P5:** VOP1 `not`, compare VOPC, b2i32 e select/VCC executados;
  bindings esparsos `{0,2}` preservados; TGID.x medido em `s3`; grid de 8
  workgroups validado contra ACO. Matriz 15/0/0 e regressão P5 9/3/0.

- **Constantes e controle de fluxo achatado:** varredura ACO de k = 0..100
  neste aparelho e 16 constantes de add executadas (`1..64` no campo inline
  `0x80+k`, `≥65` em duas palavras, `0` dobrado). `if`/`else` (5 VGPRs), `if`
  aninhado com dois `bcsel` (6 VGPRs) e laço de contagem constante desenrolado
  passam — o NIR os achata antes do backend. O caso aninhado exigiu emitir o
  compare preguiçosamente, porque VCC é um único registrador de wave. Matriz
  35/2/0.

## Restante do compute

1. **Store condicional.** Precisa de máscara de execução (`v_cmp`,
   `s_and_saveexec_b64`, restaurar `exec`); é encoding a medir neste aparelho,
   e o allocator não muda porque a execução continua linear.
2. **Laço de contagem variável.** Precisa de branch para trás e de live range
   sobre grafo, o que exige reescrever a análise de tempo de vida.

## Graphics (estado em 2026-10-01)

**Ludashi:** Cuphead DX11/x64 e GTA DX9/x86 no S926B iniciam com 0018,
mas corrupção e device loss nos dois. Stock sem loss na janela, sem artefatos
pelo relato. Próximo teste do usuário: diag1, só trocar ICD mantendo auto,
BCn=3 e Proton 11/DXVK 2.3.x por jogo. Não repetir configurações do GameNative
como se os runtimes fossem idênticos. Sem novo fix nem percentual de aprovação.
[Logs preservados, imagens e investigação priorizada](../../../data/devices/SM-S926B/2026-10-01-winlator-games-05/RESULTS.md).

Série vigente **0001–0018**: import FD do descriptor heap GPU 32-bit
corrigido e PROVEN no S926B, 13 PASS/1 SKIP; 220/220 contra 0017,
210/220 stock, ABI/P6/AHB intactos. **GTA continua FAIL** no 0018 com
descriptor buffers ativos e efetivamente desligados. Auto × opaque mantendo
0018/off também foi coletado e falhou (12,082 s do reset ao loss).
[Fix e testes do jogo](../../../data/devices/SM-S926B/2026-10-01-gta-import-va32-03/RESULTS.md).

**Próximo: primeira falha observável, não outro workaround cego.** Addon
diag1/ZIP Quasar-v0.1.8-diag1 separado, logger 256 eventos + raw erro/errno,
duração/sync/IBs/origem da perda de device. Compilação/replay/parser e logger
CPU/coletor no S926B PASS; execução ICD/GTA NOT TESTED. Selecionar o novo ID mantendo
opaque/off e usar coletor sem fechar jogo. Produção permanece 0001–0018.
[Instrumentação e critério de captura](../../../data/devices/SM-S926B/2026-10-01-gta-diag1-04/RESULTS.md).

Feito no SM-S721B com a série de patches 0001–0015 e confirmado no SM-S926B
com um build só do repositório (mais o 0016), mantendo as matrizes compute
(ABI `9/3/0`, P6 `35/2/0`) como regressão em todo ICD:

1. ~~Primeiro triângulo~~ — determinístico desde P6.9c (bloco Samsung `CVC_*`).
2. ~~Pipeline vertex/fragment e estado de rasterização~~ — Nível 1 (P7.0).
3. ~~Texturas, depth e blending~~ — Nível 1: 210/220 resultados idênticos ao
   stock em 57 cenas.
4. ~~WSI Android~~ — Nível 2 (P7.1): aplicações DX9–DX12, Vulkan e OpenGL na
   tela no GameNative.
5. **P7.2, compatibilidade 64-bit OPEN:** TF/counter/query falha, quatro casos
   de compute image/texel/null falham no padrão e passam com wave64 exigida.
   Buffers robust/null e UBO/SSBO dynamic + array não uniforme/dispatch
   indireto passam. Sem mudanças no ICD ou no compiler.
6. CTS focado e aplicações reais — Nível 2 no SM-S926B e Winlator ainda não
   validados aqui; 32 bits/WoW64/imported-memory adiado por pedido do usuário.

Exceção solicitada pelo usuário: fix p71e **integrado no 0017**, com a base
p71d, preservando nosso 0016/RMILAYOUT=1. Política, opaque placed, native DMA
roundtrip, AHB e regressão provados no S926B. O PR #4 confirmou depois
TestD3D x86 a 55–60 fps com auto usando p71e original no S721B, Proton 10
ARM64EC e DXVK 2.7.1. Ganho atribuído ao fix portado no 0017; fonte original
disponível como referência. GTA SA com 0017/r2 no S926B foi testado depois:
inicia com Proton 10 ARM64EC-2 / DXVK 2.7.1 GPLAsync, mostra 3D e congela.
DXVK info confirma device loss em dois lançamentos; Samsung capturado
continua após reset D3D9, sem loss na janela. Present/BadImplementation
existe nos dois. O A/B posterior no 0018 desligou de fato descriptor buffers
e também falhou; opaque/off foi coletado depois e também falhou.
Há fix nativo de import, mas não fix nem PASS de gameplay/FPS estável.
[Diagnóstico](../../../data/devices/SM-S926B/2026-10-01-gta-sa-dxvk-info-02/RESULTS.md).
[Revisão da fonte e escopo](../../../quasar/docs/p71e-source-review-20261001.md).
[Resultados](../../../data/devices/SM-S926B/2026-10-01-p71f-memory-fix-01/RESULTS.md).

[Matriz DXVK](../../../quasar/docs/dxvk-compatibility.md). 210/220 é Quasar × stock; 220/220 do
0016 é contra o ICD anterior. As matrizes compute continuam ABI 9/3/0, P6
35/2/0; recursos novos do probe usam **ACO**, não ampliam o backend Quasar.

Detalhe em [`graphics-evidence.md`](../../../quasar/docs/graphics-evidence.md) §0t–§0y e §6. O
caminho gráfico usa ACO; o backend Quasar não participa dele.

O backlog compute permanece fail-closed: mul VOP3, constantes no add escalar
(PUSH) e nas demais operações, TGID.y/z, UBO/dynamic descriptors/arrays, store
condicional, laço de contagem variável, LDS/barriers, atomics e
images/samplers. Nada disso é promovido a suportado; a fronteira está medida o
bastante para o bring-up gráfico começar, e `if`/`else` mais laços de contagem
conhecida já passam, o que torna um shader gráfico simples plausível dentro do
subconjunto atual.

A matriz consolidada de compute (PROVEN / IMPLEMENTED / NOT TESTED /
UNSUPPORTED) está em [`compute-matrix.md`](../../../quasar/docs/compute-matrix.md). A tabela de o
que o frontend aceita e por que recusa o resto está em
[`nir-acceptance.md`](../../../quasar/docs/nir-acceptance.md).

## Etapas posteriores

- semaphores/fences Vulkan GPU-real e regressões CTS focadas;
- images/samplers e operações de memória adicionais no backend Quasar.

O status consolidado e as porcentagens por frente estão em
[`../../docs/current-status.md`](../../../docs/current-status.md).
