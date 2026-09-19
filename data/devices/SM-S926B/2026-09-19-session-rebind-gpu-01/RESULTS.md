# Quasar: rebind de programa na mesma sessão SGPU — 2026-09-19

## Resultado

PASS no SM-S926B, firmware `S926BXXSHDZH3`. Uma única sessão executou:

1. programa SSBO `input[0] + 1 -> output[16]`;
2. rebind no mesmo BO de programa para `input[0] + 2 -> output[16]`;
3. novo dispatch com o programa `+2`;
4. controle com o dispatch omitido.

Não houve retry. O runner terminou com exit code 0 e
`session_rebind_gpu=PASS`.

| Fase | Readback | Seqno | Changed | Guards |
| --- | ---: | ---: | ---: | ---: |
| `+1` | `13579be0` | 1 | 1 | 0 |
| rebind `+2` | sem CS | permanece 1 | 0 escritas CPU no BO de dados | — |
| `+2` | `13579be1` | 2 | 1 | 0 |
| sem dispatch | `13579be1` | 3 | 0 | 0 |

Seed: `13579bdf`. O input SSBO em índice 0 permaneceu `13579bdf` nos três
readbacks.

## Persistência e sincronização

Contexto 1, BO_LIST 1 e handles `1,2,3,4` permaneceram iguais. O rebind
registrou `shader_handle=3`, `data_handle=2`, `same_context=1`,
`same_bo_list=1`, `same_data_bo=1` e `output_cpu_writes=0`.

Houve exatamente uma alocação de contexto, quatro GEM_CREATE, quatro VA_MAP e
uma BO_LIST_CREATE. Os três dispatches tiveram CS/WAIT com raw=0/errno=0 e
`wait_union_raw=0`. O rebind, entre seqnos 1 e 2, fez CACHE_CPU e CACHE_GPU do
handle 3 e não emitiu CS.

O teardown teve uma BO_LIST_DESTROY, quatro VA_UNMAP, quatro GEM_CLOSE e uma
CTX_FREE. Close retornou 0, fd fechado e retirement não adiado.

As sete consultas antes/depois registraram `hangs=0`, `reset=0`, flags 0,
state2 flags 0 e `fault_count=0`. Nenhuma linha nova de fault/hang/reset SGPU,
AMDGPU ou Xclipse apareceu no logcat. `dmesg` continuou negado pelo Android;
portanto não existe visibilidade completa do kernel.

## Build e proveniência

- NDK: `C:\Users\usuario\android-ndk-r29`, target
  `aarch64-linux-android34`.
- Flags: C11, `-Wall -Wextra -Werror -O2 -g -fPIE`, PIE e max page size 16 KiB.
- Análise estática Clang executada em cada fonte pelo script de build.
- Binário SHA-256:
  `C07CED1293A4B1DAC0AFF70D6297ECFC4EA16A807E9C05036903F210D07FB685`.
- `run.log` SHA-256:
  `54D09BD2AD5C1F483F3F4055B9633E0F2422D293003BCCE63FD760F8BCFD185F`.
- Execução: 2026-09-19 13:38:37 UTC, serial `RQCWC05E23D`.

Os arquivos `inputs.json`, `run.json`, identidade, logcat e dmesg preservam
comando, horários, exit codes e hashes. `.gitattributes` agora trata logs em
`data/devices` como bytes, evitando repetir a normalização CRLF/LF que quebrou
hashes históricos.

## Escopo da prova

Foi comprovada a troca do programa completo em um BO já mapeado após uma fence,
mantendo o BO de dados e os demais recursos. Isso ainda não comprova ISA
genérica, rebind com alias in-place, tamanhos 128/256 KiB, troca de descriptor,
dimensões de dispatch, gráficos, WSI ou RADV/ACO.

O passo seguinte com dois pipelines SPIR-V/NIR compatíveis também passou em
`2026-09-19-nir-rebind-gpu-01`. Próximo: testar troca controlada de descriptor
e BO de dados separadamente.
