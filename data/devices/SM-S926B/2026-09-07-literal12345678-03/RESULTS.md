# SPIR-V → literal `0x12345678` → GPU — 2026-09-07

O parser restrito reconheceu o SPIR-V compilado pelo Samsung reference (`spirv_parse_rc=0`,
`constant=305419896`, `index=16`, local size `1,1,1`). O emissor C recebeu essa
IR e o backend executou no S926B sem carregar BO nativo capturado.

| log | entrada | readback | resultado |
| --- | --- | --- | --- |
| `submit-spirv-retry` | `01020304` | `1336597C` | fence, 1 palavra, 0 guardas |
| `wrap-spirv-retry` | `EDCBA988` | `00000000` | fence, 1 palavra, 0 guardas |
| `no-dispatch-spirv-retry` | `01020304` | `CAFEDEAD` | fence, 0 alterações |

Em todos: `CS_SUBMIT raw=0 errno=0`, `WAIT_CS raw=0 errno=0`, `seqno=1`,
`fd_closed=1`, contexto sem hangs/reset e `fault_count=0`. Os três logs iniciais
(`submit-spirv.log`, `wrap-spirv.log`, `no-dispatch-spirv.log`) preservam a
falha de preparação causada por caminho remoto incorreto; não houve abertura da
GPU nessa tentativa. Os logs `*-retry` são a execução corrigida.

## Interpretação

Confirmado o fluxo completo para um literal de 32 bits capturado:
SPIR-V → IR → emissor → BO/VA/BO-list/IB → CS/WAIT fence → readback. O parser
continua restrito ao único fluxo compute conhecido; não há NIR/ACO ou ISA geral.
