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

## Em andamento: generalização segura

1. **Encoding de ALU medido no S926B, um opcode por vez** (sub, bitwise,
   compare, select). A estrutura já não é o limite; faltam os campos de
   operando lidos do binário ACO desta peça, como foi feito para os IDs
   empacotados. Não por analogia.
2. Constantes além de `{1,2}` no add imediato: o campo inline codifica 0..64,
   mas largura de campo não é evidência de execução.
3. Workgroup ID para grids multi-workgroup: medir em qual SGPR o id chega com
   `TGID_*_EN` ligado. Z de workgroup precisa de `TIDIG_COMP_CNT=2`, cuja
   entrega nunca foi medida nesta peça.
4. Recursos: UBO, offsets dinâmicos, arrays de descriptors, sempre fail-closed.
5. CFG: blocos, branches, phi, loops. Trabalho novo — o XIR não tem branch e o
   allocator calcula live range sobre índice linear, válido só dentro de um
   bloco. Depois LDS/barriers/atomics.
6. Corrigir a dívida da suíte histórica sem reescrever evidência antiga.

A tabela de o que o frontend aceita e por que recusa o resto está em
[`nir-acceptance.md`](nir-acceptance.md).

## Etapas posteriores

- semaphores/fences Vulkan GPU-real e regressões CTS focadas;
- images/samplers e operações de memória adicionais;
- graphics;
- WSI/apresentação.

O status consolidado e as porcentagens por frente estão em
[`../../docs/current-status.md`](../../docs/current-status.md).
