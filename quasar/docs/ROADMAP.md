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
  contaminação ACO↔Quasar medida nas duas direções.

## Em andamento: generalização segura

1. Generalizar a ALU do emitter (sub, mul, shifts, bitwise, compare, select)
   com encoding evidenciado no S926B, não por analogia.
2. Múltiplos valores vivos em kernel real, validando `num_vgprs` derivado.
3. Y/Z separados (`TIDIG_COMP_CNT=2`) e workgroup ID para grids
   multi-workgroup — limites do emitter, não da ABI.
4. Recursos: UBO, offsets dinâmicos, arrays de descriptors, sempre fail-closed.
5. CFG: blocos, branches, phi, loops — depois LDS/barriers/atomics.
6. Corrigir a dívida da suíte histórica sem reescrever evidência antiga.

## Etapas posteriores

- semaphores/fences Vulkan GPU-real e regressões CTS focadas;
- images/samplers e operações de memória adicionais;
- graphics;
- WSI/apresentação.

O status consolidado e as porcentagens por frente estão em
[`../../docs/current-status.md`](../../docs/current-status.md).
