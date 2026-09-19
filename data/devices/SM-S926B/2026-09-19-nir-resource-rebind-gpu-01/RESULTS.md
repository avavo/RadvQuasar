# Quasar: rebind de BO/descriptor após Mesa NIR — 2026-09-19

## Resultado

PASS no SM-S926B, firmware `S926BXXSHDZH3`, sem retry. Um módulo SPIR-V
`SSBO[0] + 1 -> SSBO[16]` percorreu Mesa 24.3.4 `spirv_to_nir`, lowering
Xclipse, XIR e o emissor restrito. A mesma sessão então substituiu somente o
BO de dados, corrigiu os dois DWORDs de endereço do descritor e recriou o
BO-list. Contexto, IB BO, shader BO e descriptor BO foram preservados.

Antes da primeira fence, a tentativa foi recusada com `-EPERM`,
`validation_before_ioctl=1` e nenhum `op=` no intervalo de rejeição. Após
seqno 1, a troca passou:

| Recurso | Antes | Depois |
| --- | ---: | ---: |
| contexto | 1 | 1 |
| BO-list | 1 | 2 |
| handles IB/data/shader/descriptor | `1,2,3,4` | `1,5,3,4` |
| VA do BO de dados | `0x300080000` | `0x300180000` |
| seed | `13579bdf` | `2468ace0` |

| Fase | Readback | Seqno | Changed | Guards |
| --- | ---: | ---: | ---: | ---: |
| BO original | `13579be0` | 1 | 1 | 0 |
| rebind de recurso | sem CS | permanece 1 | seed único no novo BO | — |
| BO novo | `2468ace1` | 2 | 1 | 0 |
| sem dispatch | `2468ace1` | 3 | 0 | 0 |

O BO-list antigo foi destruído e o BO de dados antigo recebeu VA_UNMAP,
munmap e GEM_CLOSE antes do segundo submit. O teardown final destruiu o novo
BO-list, quatro VAs/BOs e o contexto; fd fechado e retirement não adiado.

## Fences e diagnóstico

Foram três CS e três WAIT_CS, todos raw 0/errno 0/status 0. As sete consultas
antes/depois reportaram `hangs=0`, `reset=0`, flags 0, state2 flags 0 e
`fault_count=0`. Não surgiu linha nova relevante no logcat. `dmesg` foi negado,
portanto a visibilidade do kernel continua incompleta.

Resultado final: `nir_resource_rebind_gpu=PASS`, exit code 0.

## Build e proveniência

- NDK r29, `aarch64-linux-android34`.
- Cliente SHA-256:
  `E8B39A6EAD390795851E28879BE4DFEAC85B4726CC70F61EB809D5E808C27749`.
- SPIR-V SHA-256:
  `A27F0E27DD6AE86AF76207EA25EBECB59167AC02970822D700DE30BB321B39CE`.
- `run.log` SHA-256:
  `5DEBE4AFECF7084C88E03EF02B429771F9D34F9774A45C4F3C85F393A4FC16C9`.
- Execução: 2026-09-19 14:03:19 UTC, serial `RQCWC05E23D`.

## Escopo e próximo passo

Isto comprova troca de um único SSBO raw de 64 KiB, em duas VAs já validadas,
para o kernel fixo `SSBO[0] + 1 -> SSBO[16]`. Não prova múltiplos bindings,
descriptor arrays, tamanhos arbitrários, dimensões de dispatch, imagens,
gráficos, WSI ou RADV completo.

Próximo experimento mínimo: dois bindings SSBO com descritores independentes,
começando por uma cópia `binding0[0] -> binding1[16]`, mantendo o mesmo gate
fail-closed e uma captura Samsung como oráculo.
