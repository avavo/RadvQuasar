# Design

## Caminho alvo

```text
Vulkan app → RADV → canonical NIR → Quasar lowering → XIR → Xclipse emitter
           → RADV/Quasar winsys adapter → SGPU KMD → Xclipse 940
```

O caminho atualmente comprovado começa no cliente Quasar, não no Vulkan:

```text
SPIR-V → Mesa NIR → Quasar lowering → XIR → emitter
       → pipeline/session Quasar → SGPU KMD → S926B
```

`sgpu_pipeline_create_nir_shader()` é a fronteira entre os dois diagramas. O
chamador mantém ownership do `nir_shader`; Quasar copia apenas o contrato
semântico, XIR e programa validados. Essa escolha permite que RADV continue
controlando cache/lifetime de NIR e pipeline.

O overlay atual usa a função menor `sgpu_nir_compile_program()` dentro de
`radv_compile_cs`: clona o NIR, compila em shadow e descarta a saída, deixando
ACO intocado. Isso valida build/link e mantém ownership, mas ainda não conecta
o programa ao objeto RADV nem ao submit.

## Separação de responsabilidades

- Mesa/RADV: API Vulkan, objetos, pipeline cache, NIR canônico, filas e command
  buffers.
- Quasar compiler: subconjunto fail-closed, XIR e emissão Xclipse 940.
- Adaptador winsys: converte BO/VA/residência/sync do RADV para a implementação
  Quasar já comprovada.
- Backend Quasar: SGPU UAPI, recursos, submit, WAIT_CS, readback e teardown.

O fork 920 sugere separar `cp_gfx`, `shader_isa`, `descriptor_gfx` e
`register_map`; o 940 não deve ser habilitado por um único `gfx_level` nem só
por `pci_id == 0x73a0`.

## Gates atuais

Somente set0/binding0, SSBO raw de 64 KiB e formas explicitamente aceitas.
Recursos adicionais, dimensões, instructions e descriptors são adicionados
apenas após prova no S926B. Graphics e WSI permanecem fora do escopo.

Veja o [relatório de integração](../../data/devices/SM-S926B/2026-09-19-radv-integration-01/RESULTS.md).
