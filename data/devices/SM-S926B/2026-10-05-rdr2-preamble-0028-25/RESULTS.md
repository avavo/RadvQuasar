# 0028 — preâmbulos liberados com a GPU ainda usando (RDR2), SM-S926B, 2026-10-05

Continuação de [0027](../2026-10-05-rdr2-pws-0027-24/RESULTS.md).
Patch: [0028](../../../../quasar/radv-integration/mesa-26.3-devel/preamble-lifetime-20261005/README.md).

## Diagnóstico `rdr2-pws1` no jogo (15:21–15:35)

geom5 + recorder + marcadores do ME (`READY version=rdr2-pws1 baseline=0027`, PID 27715). O
usuário não viu `ERR_GFX_STATE` (o guard do diagnóstico não propaga o DEVICE_LOST), mas o FPS
caiu a 1–0 com resets repetidos. [Trecho](raw/rdr2-pws1-excerpt.log) ·
[eventos de BO no instante](raw/rdr2-pws1-lifetime-at-fault.txt). Log integral privado em
`quasar/build-rdr2-pws1-20261005-01/`.

Ordem dos eventos, ~276 s depois da criação do dispositivo:

1. `bo.create` de 1.609.728 bytes (`flags=0x44`, sem acesso de CPU): anéis de tessellation da
   fila (o `rdr2-lt1` mostrou depois `PREAMBLE_UPDATE tess=0->1`, sem scratch; corrigido aqui).
2. `bo.create` de três BOs de 81.920 bytes: os três preâmbulos novos.
3. `bo.destroy` dos três preâmbulos antigos (ids 1221–1223, 276 s de idade) com os CS 17539 e
   17541 ainda pendentes (`BO_DESTROY_REFERENCED_BY_PENDING_CS`). O BO 1221 é o IB de
   preâmbulo de 96 B usado em todos os submits anteriores.
4. GPF 4→5, page fault em `0x8001100d4000`: exatamente o início do BO 1222 destruído.
5. Primeiro STALL (CS 17547): `STALL_POS after=draw:724 next=draw:725`, com shaders ocupados
   (`GRBM_STATUS=0xaa71202c`: SPI/GE/PA/SX busy). Depois disso, um timeout a cada poucos
   segundos (GTO 29→115 até o jogo ser fechado).

Causa: `radv_update_preamble_cs` destrói na hora os preâmbulos, o scratch e os rings antigos
quando algum deles cresce (aqui, a criação dos anéis de tessellation). O RADV pode fazer isso porque no amdgpu o kernel mantém o BO vivo até os
fences dos CS que o referenciam; o submit do sgpu não anexa esses fences
([revisão do kernel](../2026-10-05-rdr2-sync-ab-21/kernel-lifetime-review.md)). A GPU então lê
memória liberada: page fault quando o VA fica livre, dado errado quando o VA já foi reutilizado.

O momento bate com as outras rodadas pós-0026: geom4 perdeu o dispositivo 269 s após a carga e
geom5 313 s após a carga. No diag3 (geom2, ainda sem o 0026) o primeiro STALL veio aos 234 s, antes
da recriação dos preâmbulos aos 281 s; aquele primeiro hang tinha outra causa (scratch sem base).

Os STALLs seguintes desta rodada (`after=dispatch:4`, depois "antes do primeiro marcador" de um
command buffer) vêm depois do primeiro fault e do reset; não foram analisados como causas
independentes.

O marcador `STALL_POS` foi validado antes num STALL controlado (dispatch de 800 ms, limiar
300 ms): compute "todos os marcadores passados" com dispatch rodando, gráfico "antes do primeiro
marcador" esperando a dependência.

## Correção (0028)

No Xclipse, antes de destruir preâmbulos/scratch/rings antigos, espera a fila ficar ociosa
(`ctx_wait_idle` do ring da fila, até 10 × 1 s). Só roda quando os rings crescem e já existe
preâmbulo anterior. Sem recorder.

## Validação do geom6 (geom5 + 0028), ICD `71a9dc787d8db940…`

- Geometria 10/10 ([raw/geometry-geom6](raw/geometry-geom6)).
- Scratch: `fs_scratch` `30ec87ce` (= stock), `scratch_waves` 65.536 threads exatos
  ([raw/scratch-geom6](raw/scratch-geom6)); esses casos passam pela criação do scratch.
- `copy_barrier` 30 s: 4.000 submits, 0 erro ([raw/barrier-geom6](raw/barrier-geom6)).
- P7.2 9/9 ([raw/p0028](raw/p0028)); Nível 1 220/220 ([raw/regression-compare.txt](raw/regression-compare.txt)).
- Contadores sem mudança durante as regressões (120/5/115, valores deixados pela rodada do jogo).

Antes/depois fora do jogo **não testado**: o reproducer natural (crescer o scratch com CS na
fila) é a sonda `grow`, que reiniciou o aparelho em 2026-10-05 e não será repetida.

Pacote `AMD_RADV_Quasar_v0.2.5_geom6.zip` (só `meta.json` + `vulkan.quasar.so`), sha256
`390f95285f253a8f007ded2bd609faf007601dc37deb5b7c1ff15442add6a988`, no Download do aparelho,
conferido por hash. RDR2: **não testado**.

## RDR2 com o geom6: ainda trava (15:42–15:46)

Maps do RDR2.exe (PID 17812) com `Quasar 940 v0.2.5-geom6/vulkan.quasar.so`. Driver carregado às
15:42:27; `vk_device_set_lost` às 15:46:55, 268 s depois (geom4 269 s, geom5 313 s). GHG 120→121,
GTO 115→116, **GPF sem mudança** (5). O page fault no preâmbulo antigo não se repetiu, mas o hang
continua no mesmo instante da recriação dos preâmbulos. **O 0028 não resolve o hang sozinho.**

Próximo: diagnóstico `rdr2-lt1` = geom6 + recorder + marcadores do ME
([patch](../../../../quasar/radv-integration/mesa-26.3-devel/preamble-lifetime-20261005/diag-rdr2-lt1.patch))
+ linha `PREAMBLE_UPDATE` a cada recriação (tamanhos antes/depois de scratch/rings). Validado:
STALL controlado localizado dentro do dispatch, `PREAMBLE_UPDATE` nas sondas de scratch,
geometria 10/10, `copy_barrier` 20 s sem erro, contadores parados.
`AMD_RADV_Quasar_v0.2.5_rdr2_lt1.zip`, ICD `fac3943a34adfc10…`, sha256
`1faac0e5e7b746b83e1bc2933fa15abbc46d17892d45aa4d861f6c14c92b3795`, no Download do aparelho.
