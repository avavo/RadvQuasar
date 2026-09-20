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
| 6. Fronteira RADV | concluída no subconjunto | NIR Quasar instalado como binary/config RADV, sem ACO |
| 7. Primeiro Vulkan Compute | concluída no subconjunto | app Vulkan real: dois SSBOs, 64 lanes, readback +1 |
| 8. Generalização compute | em andamento | ampliar ABI/operações/workgroups com testes fail-closed |
| 9. Graphics e WSI | fora do escopo atual | só após compute Vulkan estável |

## Prioridade imediata

1. Preservar o gate atual como regressão: dois SSBOs, wave64, local 64×1×1,
   `program_installed=1`, sem ACO e sem fallback em rejeição.
2. Remover o perfil fixo de `ac_shader_config` somente quando o emitter puder
   devolver SGPR/VGPR/float-mode/RSRC derivados e testados.
3. Separar a chave/cache de pipeline do seletor por ambiente antes de tornar o
   backend uma opção persistente do driver.
4. Ampliar uma dimensão por vez: constantes/offsets já provados, depois outro
   local size ou operação, sempre com Vulkan readback e fail-closed.
5. Corrigir a portabilidade da suíte histórica de evidências (blobs externos e
   hashes CRLF/LF) sem alterar hashes ou fabricar capturas ausentes.

## Gates

- S926B é a autoridade para registradores, ISA, descritores e sincronização.
- Xclipse 920 é referência arquitetural, não configuração 940 pronta.
- CPU signal não conta como GPU completion.
- Um teste host não promove capability de hardware.
- Binding 1, dois recursos e address arithmetic por VGPR estão provados apenas
  para o shader e o ABI descritos no relatório atual.
- “RADV funcional” significa aqui o slice compute exato; não implica cobertura
  geral Vulkan, CTS, graphics ou WSI.
