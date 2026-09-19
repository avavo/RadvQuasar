# Roadmap do módulo Quasar

Atualizado em 2026-09-19.

## Concluído no subconjunto atual

- memória/VM e lifecycle de BO;
- submission, IB/CS, fence e readback;
- relocations, descriptor raw e pipeline reutilizável;
- Mesa NIR → XIR → emitter restrito;
- sessões persistentes e rebind pós-fence;
- fronteira de NIR emprestado validada no host e no S926B.

## Em andamento: Stage RADV

1. Build Android Mesa 26.2.1/RADV com NDK r29: concluído no host, 839/839.
   Overlay shadow RADV→Quasar: concluído no host, 843/843.
2. Perfil físico explícito Xclipse 940/chip rev `0x02600200`.
3. Adapter de `radv_winsys` para BO/VA/submit/sync Quasar.
4. Hook de `radv_pipeline_compute.c` para NIR emprestado.
5. Dispatch Vulkan real no contrato mínimo set0/binding0/+1.

## Depois do primeiro dispatch Vulkan

- tabela geral de recursos e descriptors;
- dois bindings somente após prova independente no S926B;
- workgroups/dimensões e local invocation IDs;
- ampliação incremental do compiler;
- semaphores/fences Vulkan GPU-real e regressões CTS focadas.

Graphics e WSI continuam fora do escopo. O status consolidado está em
[`../../docs/current-status.md`](../../docs/current-status.md).
