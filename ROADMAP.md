# Quasar roadmap

Atualizado em 2026-09-19. O projeto avança por evidência no S926B, não por
quantidade de código. O status vigente está em [docs/current-status.md](docs/current-status.md).

| Fase | Estado | Critério de saída |
| --- | --- | --- |
| 0. Identidade, kernel e UAPI | concluída no alvo | device/chip rev/família e ABI versionados |
| 1. BO, mmap, VA e BO-list | concluída no subconjunto | lifecycle e teardown no S926B |
| 2. IB, CS, fence e readback | concluída no subconjunto | efeito GPU, WAIT_CS, guards e controles |
| 3. Relocations e pipeline | concluída no subconjunto | programa/descriptor relocáveis e objeto CPU reutilizável |
| 4. Mesa NIR → XIR → emitter | concluída no subconjunto | kernels explicitamente aceitos executam no alvo |
| 5. Sessão/rebind | concluída no subconjunto | programa e BO de dados trocados somente pós-fence |
| 6. Fronteira RADV | em andamento | hook shadow já liga; falta chamada runtime segura e instalação |
| 7. Primeiro Vulkan Compute | próximo milestone | app Vulkan real produz readback +1 no S926B |
| 8. Generalização compute | futura | descriptors, bindings, dimensões e operações adicionados por prova |
| 9. Graphics e WSI | fora do escopo atual | só após compute Vulkan estável |

## Prioridade imediata

1. Baseline concluída: JimVulkan/Mesa 26.2.1 RADV compila 839/839 para
   Android/aarch64 com NDK r29 (**PROVADO SOMENTE NO HOST**).
   O overlay shadow Quasar também compila e liga, 843/843.
2. Criar perfil explícito do chip rev `0x02600200`; não ativar o 940 só por
   `pci_id == 0x73a0`.
3. Adaptar a interface winsys RADV ao backend Quasar sem substituir BO/VA/
   submit/fence já comprovados.
4. No primeiro pipeline compute, entregar o NIR canônico à
   `sgpu_pipeline_create_nir_shader()`.
5. Roteiar um dispatch Vulkan set0/binding0/64 KiB/+1 e exigir fence, readback,
   guards, controle sem dispatch e estados sem fault/reset.

## Gates

- S926B é a autoridade para registradores, ISA, descritores e sincronização.
- Xclipse 920 é referência arquitetural, não configuração 940 pronta.
- CPU signal não conta como GPU completion.
- Um teste host não promove capability de hardware.
- Binding 1, dois recursos e address arithmetic por VGPR permanecem fechados
  até existir evidência correspondente no checkout atual.
- Nenhuma etapa declara “RADV funcional” antes de uma chamada Vulkan real.
