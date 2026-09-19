# Hardware evidence

O alvo atual é SM-S926B (`e2s`), firmware `S926BXXSHDZH3`, Xclipse 940 /
Exynos 2400. A consulta SGPU registra `device=0x73a0`,
`chip_rev=0x02600200`, família 147 e `/dev/dri/renderD128`.

## Provas fortes no aparelho

- BO, mmap, VA, BO-list e teardown.
- Contexto compute, IB, CS, seqno e WAIT_CS.
- Efeito de memória GPU com readback, guards e controle sem dispatch.
- Relocation de programa e descriptor.
- Mesa SPIR-V/NIR restrito → XIR → emitter → GPU.
- Sessão persistente, rebind de programa e rebind isolado do BO de dados,
  descriptor e BO-list, sempre após fence.
- NIR pertencente ao chamador atravessando a nova fronteira de integração.
- Ponte direta NIR → programa Quasar, com equivalência byte a byte antes dos
  mesmos bytes completarem três submits.

O relatório e os logs mais novos estão em
[`2026-09-19-radv-integration-01`](../../data/devices/SM-S926B/2026-09-19-radv-integration-01/RESULTS.md)
e [`radv-nir-seam-gpu-02`](../../data/devices/SM-S926B/2026-09-19-radv-nir-seam-gpu-02/run.log).

No host, o RADV Android base passou 839/839 e o overlay shadow Quasar passou
843/843, com `sgpu_nir_compile_program` ligado no ICD. Isso é evidência de
build/link, não evidência de execução RADV ou compatibilidade 940.

## O que a evidência não prova

- Vulkan/RADV real, VkQueue ou command buffer RADV.
- Dois bindings ou dois SSBOs independentes.
- Múltiplas lanes, address arithmetic por VGPR ou compilador genérico.
- Imagens, formatos, graphics, WSI ou apresentação.
- Equivalência integral entre Xclipse 920 e 940.

GPUInfo Windows e forks externos são fontes de hipóteses. Somente execução
controlada no S926B promove comportamento específico do 940.
