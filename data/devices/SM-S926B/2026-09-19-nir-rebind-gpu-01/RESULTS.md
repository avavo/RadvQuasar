# Quasar: dois pipelines Mesa NIR na mesma sessão SGPU — 2026-09-19

## Resultado

PASS no SM-S926B, firmware `S926BXXSHDZH3`, sem retry. Dois módulos SPIR-V
distintos percorreram:

SPIR-V → Mesa 24.3.4 `spirv_to_nir` → NIR → lowering Xclipse → XIR → emissor
restrito → pipeline → sessão SGPU persistente.

O primeiro módulo representa `SSBO[0] + 1 -> SSBO[16]`; o segundo,
`SSBO[0] + 2 -> SSBO[16]`. Ambos foram comparados integralmente com os
emissores próprios antes da abertura da GPU.

Antes da primeira fence, a tentativa de rebind foi recusada com `-EPERM`,
`validation_before_ioctl=1` e `program_unchanged=1`. Após seqno 1, o mesmo
rebind passou preservando contexto, BO_LIST, BO de dados, VAs e handles.

| Fase | Readback | Seqno | Changed | Guards |
| --- | ---: | ---: | ---: | ---: |
| pipeline NIR `+1` | `13579be0` | 1 | 1 | 0 |
| rebind pipeline NIR `+2` | sem CS | permanece 1 | 0 escritas CPU no BO de dados | — |
| pipeline NIR `+2` | `13579be1` | 2 | 1 | 0 |
| sem dispatch | `13579be1` | 3 | 0 | 0 |

Seed `13579bdf`; o input em SSBO[0] permaneceu inalterado nos três readbacks.

## Recursos, fences e diagnóstico

Uma única alocação de contexto, quatro GEM_CREATE, quatro VA_MAP e uma
BO_LIST_CREATE. Contexto 1, BO_LIST 1 e handles `1,2,3,4` permaneceram iguais.
Foram três CS e três WAIT_CS com raw=0/errno=0 e status 0. O rebind aceito fez
CACHE_CPU/CACHE_GPU somente do BO de programa e não emitiu CS.

As sete consultas antes/depois tiveram `hangs=0`, `reset=0`, flags 0,
state2 flags 0 e `fault_count=0`. Não surgiu linha nova de fault/hang/reset
SGPU, AMDGPU ou Xclipse no logcat. `dmesg` foi negado, logo a visibilidade do
kernel continua incompleta.

Teardown: uma BO_LIST_DESTROY, quatro VA_UNMAP, quatro GEM_CLOSE, uma CTX_FREE;
close 0, fd fechado, retirement não adiado. Resultado final:
`nir_session_rebind_gpu=PASS`, exit code 0.

## Build e proveniência

O cache histórico Mesa/NIR não estava versionado. Ele foi reconstruído do
tarball oficial Mesa 24.3.4, SHA-256
`E641AE27191D387599219694560D221B7FEAA91C900BCEC46BF444218ED66025`,
com Vulkan/Gallium/OpenGL desativados e somente libvtn/libnir/compiler/util.

- NDK: `C:\Users\usuario\android-ndk-r29`, target
  `aarch64-linux-android34`.
- Cliente NIR SHA-256:
  `0023101C0F54AC5D454CAADADA7B18CA4389C6D9707A1AFEF5B806E9AFF5DED9`.
- SPIR-V `+1`:
  `A27F0E27DD6AE86AF76207EA25EBECB59167AC02970822D700DE30BB321B39CE`.
- SPIR-V `+2`:
  `C77496D73EAB7481F38D7CBF9623D652252E4A017CEA396A72775EA598333E63`.
- `run.log`:
  `3E033BAD0F122A212C63D9EBBBED0DDF321EBA2A46CC00BD5D92541B7B8ACB10`.
- Execução: 2026-09-19 13:47:47 UTC, serial `RQCWC05E23D`.

Os módulos foram produzidos por `glslc` do NDK a partir de
`quasar/tests/reference.comp` com `SSBO_READ` e, no segundo, `ADD_TWO`; ambos
passaram em `spirv-val --target-env vulkan1.0`.

## Escopo e próximo passo

Agora está comprovado que pipelines originados de Mesa NIR podem trocar o
programa completo dentro da mesma sessão e continuar usando o mesmo BO de
dados. Isso não generaliza o lowering, ISA, descriptors, tamanhos de recurso,
dispatch dimensions, gráficos, WSI ou RADV/ACO.

Próximo experimento mínimo: separar a atualização do descriptor do rebind de
programa, com um segundo BO de dados compatível e validação fail-closed. Antes
de gráficos, ainda faltam contrato de descriptors, múltiplos bindings e
dimensões de dispatch.
