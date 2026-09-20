# Roadmap do módulo Quasar

Atualizado em 2026-09-20.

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

## Próximo: Graphics

1. Primeiro triângulo, mantendo compute como regressão.
2. Pipeline vertex/fragment e estado de rasterização.
3. Texturas, depth e blending.
4. WSI Android.
5. CTS focado e aplicações reais.

O backlog compute permanece fail-closed: mul VOP3, constantes não varridas,
TGID.y/z, UBO/dynamic descriptors/arrays, CFG, LDS/barriers, atomics e
images/samplers. O fechamento não os promove a suportados; apenas deixa a
fronteira precisa o bastante para o bring-up gráfico começar.

A matriz consolidada de compute (PROVEN / IMPLEMENTED / NOT TESTED /
UNSUPPORTED) está em [`compute-matrix.md`](compute-matrix.md). A tabela de o
que o frontend aceita e por que recusa o resto está em
[`nir-acceptance.md`](nir-acceptance.md).

## Etapas posteriores

- semaphores/fences Vulkan GPU-real e regressões CTS focadas;
- images/samplers e operações de memória adicionais;
- graphics;
- WSI/apresentação.

O status consolidado e as porcentagens por frente estão em
[`../../docs/current-status.md`](../../docs/current-status.md).
