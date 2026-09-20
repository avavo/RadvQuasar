# Roadmap do módulo Quasar

Atualizado em 2026-09-19.

## Concluído no subconjunto atual

- memória/VM, lifecycle de BO, IB/CS, fence e readback;
- relocations, descriptors, pipeline persistente e rebind pós-fence;
- Mesa NIR → XIR → emitter restrito;
- fronteira de NIR emprestado validada no host e no S926B;
- build Android Mesa 26.2.1/RADV com NDK r29 e overlay Quasar;
- primeiro dispatch Vulkan completo: RADV instalou código Quasar, submeteu e
  confirmou dois SSBOs, 64 lanes, resultado exato e guardas intactas;
- recusa fail-closed sem ACO para shader fora do subconjunto e regressão do
  caminho ACO normal.

## Em andamento: generalização segura

1. Derivar `ac_shader_config` do programa/metadata em vez de usar RSRC fixo.
2. Tornar o backend parte da chave do pipeline cache e reabilitar cache no
   modo Quasar.
3. Generalizar layouts de descriptor e contagem de recursos com testes
   negativos e execução no S926B.
4. Generalizar workgroups/dimensões e local invocation IDs.
5. Ampliar operações e tipos do compiler de forma incremental.
6. Corrigir a dívida da suíte histórica sem reescrever evidência antiga.

## Etapas posteriores

- semaphores/fences Vulkan GPU-real e regressões CTS focadas;
- buffers e imagens adicionais, formatos e operações de memória;
- graphics;
- WSI/apresentação.

O status consolidado e as porcentagens por frente estão em
[`../../docs/current-status.md`](../../docs/current-status.md).
