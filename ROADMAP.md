# Quasar roadmap

Atualizado em 2026-09-20. O projeto avança por evidência no S926B, não por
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
| 8a. Config/ABI/workgroup/cache genéricos | concluída no subconjunto | config derivada, gate com motivo nomeado, 1–1024 lanes em X, cache sem contaminação |
| 8b. Generalização do emissor | em andamento | registradores, ALU, recursos, CFG — cada um com teste fail-closed e execução no S926B |
| 9. Graphics e WSI | fora do escopo atual | só após compute Vulkan estável |

## Concluído em 2026-09-20

- `ac_shader_config` derivado do programa emitido, do layout do RADV e de
  constantes de perfil nomeadas, com regressão que reproduz as palavras
  lançadas e prova no aparelho de que shaders distintos geram configurações
  distintas.
- Gate ABI expresso uma vez, com motivo nomeado por recusa, mais verificação
  cruzada entre o que o RADV conclui do NIR e o que o emissor de fato lê.
- Eixo de workgroup em X generalizado de 1 a 1024 invocações, validado lane a
  lane no aparelho.
- Chave de cache com identidade do backend; as duas direções da contaminação
  ACO↔Quasar medidas, não inferidas.

## Prioridade imediata

1. **Alocação de registradores no emissor.** A janela é de dois VGPRs e `v1` é
   o registrador de endereço. É isso que bloqueia workgroups em Y/Z
   (`TIDIG_COMP_CNT > 0` pré-carrega `v1`/`v2`) e é onde ALU genérico,
   recursos e CFG vão bater. Nada acima avança antes.
2. Ampliar o conjunto de ALU com encoding evidenciado, não por analogia: hoje
   só existe `iadd` com imediato em domínio `{1}` mais `2` no offset zero.
3. Workgroup ID, para grids com mais de um workgroup.
4. Controle de fluxo: um único bloco básico hoje; sem branch não há `if`.
5. Corrigir a portabilidade da suíte histórica de evidências (blobs externos e
   hashes CRLF/LF) sem alterar hashes ou fabricar capturas ausentes.

## Gates

- S926B é a autoridade para registradores, ISA, descritores e sincronização.
- Xclipse 920 é referência arquitetural, não configuração 940 pronta.
- CPU signal não conta como GPU completion.
- Um teste host não promove capability de hardware.
- Binding 1, dois recursos e address arithmetic por VGPR estão provados apenas
  para as formas descritas no relatório atual.
- Uma configuração que executa não prova que seus bits sejam necessários: o
  ACO roda o mesmo shader com `MEM_ORDERED=1` e `RSRC3=0`, e o Quasar com
  `MEM_ORDERED=0` e `RSRC3=0x80000030`. Ambas acertam.
- UNSUPPORTED nunca é contado como PASS. A matriz de dispositivo reporta os
  três estados separadamente e falha se um caso que deveria ser recusado
  instalar.
- “RADV funcional” significa aqui o slice compute exato; não implica cobertura
  geral Vulkan, CTS, graphics ou WSI.
