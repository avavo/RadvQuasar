# Cuelgue de GPU en juegos (Xclipse 940): análisis diag7 vs RADV_DEBUG=hang, hipótesis y pruebas

Fecha: 2026-10-03. Equipo: SM-S721B (S24 FE, Xclipse 940), Mesa 26.3.0-devel Quasar.
Trabajo solo en PC (sin adb). Fuentes: `logcat-gtasa-diag7.txt`, `logcat-gtasa-0022.txt`
(solo líneas QUASAR_DIAG / DXVK / RADV del proceso del juego), árbol `C:\Users\marik\qbuild\mesa-0017`
(rama `diag7-split` = 06392f3), documentación del compañero en `wt-p71e` y cabeceras del kernel
Samsung `gc_10_4_0_sh_mask_m2.h` / `gc_10_4_0_offset_m2.h` (M2 = Xclipse 940).

Etiquetas: **MEDIDO** (en los logs), **FUENTE** (leído en código), **INFERIDO**.

## Actualización (pruebas B, A y C en S721B; detalle en §8)

- **B** (`RADV_DEBUG=syncshaders`, binario diag7): **PASA**. 4,5 min, 38 325 CS GFX + 482 de compute,
  0 STALL, contador del kernel GTO_S 3→3, 26 fps (límite del juego).
- **A** (diag8 sin variables): se cuelga a los ~40 s. El volcado muestra el **ME parado en un
  `WAIT_REG_MEM` (EQUAL, máscara 0xffffffff)** sobre el fence `gfx9_fence` del command buffer. Ese
  fence lo debería escribir un `RELEASE_MEM` con evento `CACHE_FLUSH_AND_INV_TS` (0x14) emitido por
  `radv_emit_cache_flush` → `gfx10_cs_emit_cache_flush`, es decir, un flush CB/DB de un barrier o del
  final del command buffer. **El valor esperado no está en memoria y el ME nunca lo ve: hipótesis 1
  (el evento/fence no se completa), no hipótesis 3.**
- **C** (`QUASAR_DIAG_WAIT_IDLE=1`): no lo arregla. Hubo **14 cuelgues** en 3,5 min y cada uno lo
  liberó el **timeout de 5 s + reset de GPU del kernel** (GTO_S 4→18). No hubo DEVICE_LOST solo porque
  el guard de 5 s en espacio de usuario arrancó más tarde que el reset.
- **Arreglo de producción**: rama `fix-hang-940` (sobre 2d00635 = 0022). En el 940 activa por defecto
  el comportamiento validado de `syncshaders` (modo 1) y deja dos modos más: un drenado más barato
  justo antes de cada flush TS (modo 2, sin validar) y el modo de control 0 (§9).

## 0. Resumen (análisis inicial sobre diag7, antes de las pruebas)

1. **El fallo no es de sincronización entre colas ni de syncobj.** El CS colgado (GFX seq 2340) no
   tenía esperas (`waits=[] qwait=0`); el CS anterior (2339, que esperaba al timeline de compute 6:28)
   terminó; la cola de compute estaba ociosa. El `sync.materialize ETIME` es solo el guard de 5 s
   sobre el queue-syncobj, que coincide con el timeout del kernel (GTO 2→3). **MEDIDO.**
2. **El estado de la GPU en el cuelgue es un CP esperando, no un pipeline 3D atascado.**
   Decodificado con la cabecera M2 de Samsung: GE/PA/SC/SPI/DB/CB/TA ociosos, DB/CB *clean*;
   solo PFP+ME+MEQ ocupados, `MEQ_TO_ME_NOT_RDY_TO_RCV`, sin DMA, sin SURFACE_SYNC, sin GCR, sin
   espera de partial flush ni de EOP, sin stall de TC/UTCL2, sin page fault. La firma encaja con el
   ME parado en un paquete que espera memoria (típicamente `WAIT_REG_MEM`), dentro del IB1 del
   command buffer. **MEDIDO + INFERIDO.**
3. El command buffer colgado es el 2.º de 3 de un `vkQueueSubmit` de DXVK (InitBuffer, 4320 B);
   **el mismo BO y el mismo tamaño ya se ejecutaron bien 3 frames antes** → es una carrera
   dependiente del tiempo, no un paquete inválido determinista. **MEDIDO.**
4. `RADV_DEBUG=hang` en este árbol = (a) espera CPU `ctx_wait_idle` tras cada CS, (b)
   `syncshaders`: VS/PS/CS partial flush tras **cada draw/dispatch** (incluidos meta), (c) breadcrumbs:
   `WRITE_DATA` del ME con `WR_CONFIRM` + NOP tras cada draw/dispatch/CP-DMA y al enlazar
   pipeline/descriptores, (d) batch=1 y mutex (irrelevantes aquí: diag7 ya es batch=1 y DXVK envía
   desde un solo hilo), (e) clave de shader distinta (recompila). **No añade ninguna
   invalidación/flush de caché L2/K$.** **FUENTE.**
5. Hipótesis principal: **una carrera dentro del command buffer en el 940** (evento/fence
   `RELEASE_MEM`→`WAIT_REG_MEM` de los barriers, o draws/dispatch/CP-DMA solapados) que `syncshaders`
   o la serialización del ME por los breadcrumbs ocultan. Segunda: **solape entre CS consecutivos**
   del mismo anillo (amdgpu no espera al anterior; el preámbulo sin espera no drena) que la espera
   idle oculta. Tercera: **visibilidad/coherencia de la memoria del fence** (el valor llega a DRAM
   pero el ME no lo ve).
6. Pruebas: `RADV_DEBUG=syncshaders` (ya existe, sirve con el binario diag7 actual) y un parche
   pequeño **diag8-hangsplit** que separa espera idle / breadcrumbs / syncshaders, añade un
   preámbulo de full-flush opcional y vuelca, en el momento del STALL (antes del timeout del kernel),
   el IB colgado con el valor actual de cada dirección que el CP espera, más un BPMD del kernel.

## 1. Lo que muestra el volcado diag7 (S721B, PID del juego 31625)

### 1.1 Cronología (MEDIDO, `mono_ns` del recorder)

| Momento | Evento |
| --- | --- |
| 02:11:47.4 | READY diag7-split, `SUBMIT_CONTROL requested_single_cs=1 hang_flag=0`; DXVK 2.7.1, `Transfer : (1, 0)` (DXVK usa la familia de compute de RADV como cola de "transfer") |
| t=147890.1185 | compute seq 28 (ip=1): preámbulo 192 B + IB 96 B, señala timeline 6:28 |
| t=147890.1189 | GFX 2339: preámbulo full-flush (`0x…1db4000`) + IB 64 B (`0x…d831000`, BO de IB recién creado), espera 6:28 |
| t=147890.1195 | GFX 2340: preámbulo inicial (`0x…1dc8000`) + IB **4320 B** (`0x…73e8000`), sin esperas ni señales → **queda colgado** |
| t=147890.1198 | GFX 2341: IB 19904 B, señala 5:3409 (timeline GFX de DXVK) |
| t=147890.1203 | GFX 2342: present blit 1664 B, espera binario 34 (acquire), señala 21 y 5:3410 |
| t=147890.1209 | present (submit con 0 CB): export queue-syncobj 7 → `sync.materialize` (espera CPU al último CS) |
| t=147893.024 | `STALL ip=0 seq=2340 age_ms=2903 done=2339 wait_cs=busy waits=0 qwait=0` + `STALL_REGS` |
| t=147895.260 | `FAULT sync.materialize result=-62 (ETIME) handle=7 last=cs.signal.queue value=2342 age_ms=5139` |
| +40 ms | `FORENSIC_SYS`: `GTO_S` 2→3 (timeout del kernel ≈5 s, mismo instante que el guard) |
| +250 ms | `POSTMORTEM_RESET ctx=2 flags=0x1 RESET` (sin GUILTY); luego `GHG_S` 3→4; CP ocioso a los 2 s |

User fence 2339 escrito, 2340/2341/2342 pendientes. Compute: 28/28 completados. Sin
`BO_DESTROY_REFERENCED_BY_PENDING_CS`, `destroy_pending=0`, `va_reuse_pending=0` antes del fallo (los
28 `VA_REUSE_WHILE_PRIOR_WORK_PENDING` aparecen **después** del device lost, en el desmontaje).
`PAGE_FAULT_QUERY faults=0`, `GPF_S` sin cambios.

### 1.2 Patrón por frame (≈26–30 fps, MEDIDO)

```
[compute] CS (192 B preámbulo + 96–3008 B) → signal timeline 6:N           (DXVK SdmaBuffer en cola compute)
[GFX] submit A: CB1 InitBarriers (64–96 B, espera 6:N, preámbulo full-flush)
                CB2 InitBuffer  (~4.1–4.3 KB, solo algunos frames)        ← aquí se colgó
                CB3 ExecBuffer  (~18–20 KB) → signal 5:M
[GFX] submit B: present blit (1664 B), espera acquire binario, señala present
[present] submit sin CB: export/materialize/import/transfer de syncobjs
```

Todos los `vkQueueSubmit` salen del mismo hilo (tid 31687), tanto compute como GFX: el
`trace_mtx` de `RADV_DEBUG=hang` no cambia nada en este juego. ~75 CS GFX/s y ~1 CS compute/s.

### 1.3 Registros en el STALL (+2,9 s) y en el FAULT (+5,1 s): idénticos

Decodificados con `gc_10_4_0_sh_mask_m2.h` (Samsung M2). **Ojo:** la disposición de `CP_STAT` en M2
difiere de la de gfx10 upstream; con la tabla upstream se leería erróneamente "SURFACE_SYNC/DMA busy".

| Registro | Valor | Campos activos (M2) | Lectura |
| --- | --- | --- | --- |
| GRBM_STATUS | 0xa800302c | CMDFIFO_AVAIL=12, RSMU_RQ_PENDING, DB_CLEAN, CB_CLEAN, ANY_ACTIVE, CP_BUSY, GUI_ACTIVE | ningún GE/PA/SC/SPI/DB/CB/TA busy: pipeline 3D vacío |
| GRBM_STATUS2 | 0x50000000 | CPF_BUSY, CPG_BUSY | solo CP gráfico |
| GRBM_STATUS_SE0 | 0x00000006 | DB_CLEAN, CB_CLEAN | SE limpio |
| CP_STAT | 0x80038600 | ROQ_RING_BUSY, ROQ_INDIRECT1_BUSY, PFP_BUSY, MEQ_BUSY, ME_BUSY, CP_BUSY | sin DMA_BUSY, SURFACE_SYNC_BUSY, GCRIU_BUSY, QUERY_BUSY |
| CP_STALLED_STAT1 | 0 | — | ME no espera lectura TC, write-confirm ni lectura de registro |
| CP_STALLED_STAT2 | 0x00010000 | MEQ_TO_ME_NOT_RDY_TO_RCV | el ME no acepta el siguiente paquete; sin ME_WAITING_ON_PARTIAL_FLUSH ni QU_STALLED_ON_EOP_DONE |
| CP_CPF_STATUS | 0x94000063 | POST_WPTR_GFX, CSF, ROQ_RING, ROQ_INDIRECT1, CPF_GFX, GRBM_CPF_STAT, CPF | el CP está dentro de un IB1, no en IB2 |
| CP_CPF_BUSY_STAT | 0x6 | CSF_RING_BUSY, CSF_INDIRECT1_BUSY | idem |
| CP_CPF_STALLED_STAT1 | 0x1 | RING_FETCHING_DATA | sin espera UTCL1/UTCL2 |
| CP_CPC_* | 0 | — | compute ocioso |

Interpretación (INFERIDO): el ME está ejecutando un paquete que espera sin actividad de pipeline ni
de DMA/caché. El candidato natural es `WAIT_REG_MEM` (sondeo de memoria; entre sondeos no marca
stall). Los `WAIT_REG_MEM` que RADV emite en GFX10_3 (`gfx_level` del 940) son: espera del fence de
barrier tras `RELEASE_MEM` con flush CB/DB (`radv_cs.c:229`), copias de queries con `WAIT_BIT`
(`radv_query.c`), `vkCmdWaitEvents` y semáforos de gang. En un InitBuffer de DXVK lo esperable son
los barriers (transiciones de imágenes nuevas, clears, copias).

### 1.4 Ejecución con RADV_DEBUG=hang (PID 5704, 02:16:05 → 02:21:04, MEDIDO)

| Métrica | diag7 sin hang (falla) | diag7 + `RADV_DEBUG=hang` |
| --- | --- | --- |
| `SUBMIT_CONTROL` | `hang_flag=0` | `hang_flag=1` |
| Duración | 32 s hasta FAULT | ~300 s sin STALL/FAULT, GTO/GHG sin cambios |
| CS GFX / compute | 2342 / 28 | 25368 / 317 (todos completados, `inflight=0`) |
| materialize máx. | 10,1 ms (antes del fallo) | 1,7 ms |
| FPS (relato) | ~26 | ~26 (tope del juego) |

`radv_check_gpu_hangs` usa `ctx_wait_idle` con 1 s de timeout: si algún CS se hubiera colgado o
tardado >1 s, habría saltado el informe de hang. No saltó: **ningún CS superó 1 s en 5 min**.

### 1.5 Producción 0022 (sin recorder)

DXVK arranca 02:05:25.2, `VK_ERROR_DEVICE_LOST` 02:06:19.6 (~54 s). Sin datos de CS. Coherente con
el resto (Cuphead/GTA en S926B: 30–110 s, `STALL waits=0 qwait=0` también en Cuphead UF0).

## 2. Qué cambia exactamente `RADV_DEBUG=hang` en este árbol (FUENTE)

| # | Efecto | Dónde | ¿Puede evitar el cuelgue observado? |
| --- | --- | --- | --- |
| 1 | `ctx_wait_idle` (1 s) tras **cada** ioctl CS; GPU ociosa al empezar cada CS; compute y GFX nunca se solapan; el CPU no encola trabajo adelantado | `radv_queue.c` → `radv_check_gpu_hangs` → `radv_gpu_hang_occurred` | Sí si la causa es solape entre CS (mismo anillo o entre anillos) o timing global |
| 2 | `RADV_DEBUG_SYNC_SHADERS` implícito: tras cada draw `VS_PARTIAL_FLUSH`+`PS_PARTIAL_FLUSH`, tras cada dispatch `CS_PARTIAL_FLUSH` (incluye draws/dispatch de meta: clears, copias, blits) | `radv_device.c:655`, `radv_cmd_buffer_after_draw` | Sí si es una carrera entre draws/dispatch dentro del CB, o un evento TS/EOP emitido con trabajo en vuelo |
| 3 | Breadcrumbs: `WRITE_DATA` (ME, `WR_CONFIRM=1`, BO de trace UC/GL2_BYPASS) + `NOP` tras cada draw/dispatch, **tras cada paquete CP-DMA** y operación meta de buffer; `WRITE_DATA` al enlazar pipeline, descriptores, vertex buffers, prolog/epilog | `radv_cmd_buffer_trace_emit`, `radv_save_*`, `radv_cp_dma.c:128/198`, `radv_meta_buffer.c:464` | Sí si la carrera es del ME/PFP con escrituras de memoria (CP-DMA, WRITE_DATA, EOP): cada `WR_CONFIRM` obliga al ME a esperar la confirmación de memoria |
| 4 | `max_cs_submission=1` | `radv_queue.c:1794` | **No**: diag7 ya lo hace (21/21 ioctls con 2 IB) y se cuelga |
| 5 | `trace_mtx` alrededor de todo el submit | `radv_queue.c` | **No** en GTA: un solo hilo de submit |
| 6 | `keep_shader_info` → `keep_shader_arg_info` en la clave de etapa: recompila todos los shaders (no reutiliza la caché de disco) | `radv_pipeline.c:100`, `radv_shader.c` | Improbable: en el cuelgue no hay ondas (SPI ocioso). Confusor barato de descartar |
| 7 | `debug_log_bos`, capa annotate, address-binding report, feature `deviceFaultVendorBinary` | winsys/device | No (solo CPU) |
| 8 | Breadcrumb inicial `primary_id=0` por submit | `radv_queue.c:1906` | No |

No hay en este árbol ningún `nochainedcs`; existe `RADV_DEBUG=noibchaining`, pero no aporta: el CB
colgado (4320 B) cabe en un IB y el chaining entre CB ya lo quita diag7. `RADV_DEBUG=syncshaders` y
`RADV_DEBUG=fullsync` existen y se pueden usar **sin** `hang`.

## 3. Hipótesis, ordenadas por probabilidad

| # | Hipótesis | Prob. | A favor | En contra |
| --- | --- | --- | --- | --- |
| H1 | **Carrera dentro del CB**: un evento/fence de barrier (`RELEASE_MEM` CB/DB_DATA_TS o CACHE_FLUSH_AND_INV_TS → `WAIT_REG_MEM` del `gfx9_fence`), o draws/dispatch/CP-DMA meta solapados, se pierde o queda sin efecto en el 940 (CP GFX10_3 + backend CB/DB de estilo GFX11). Lo tapan `syncshaders` (pipeline drenado antes de cada evento) y/o los `WRITE_DATA WR_CONFIRM` de los breadcrumbs | Alta | ME parado esperando con pipeline vacío; el CB es un InitBuffer (barriers/clears/copias); mismo CB pasó antes (carrera); el 940 ya tiene una carrera documentada entre draws NGG culling (workaround VGT_FLUSH en `radv_before_draw`) y según capturas previas el stock de Samsung emite un par RELEASE_MEM+ACQUIRE_MEM justo tras el draw (comentario P6.7 en `radv_after_draw`), mientras Quasar en GFX10_3 sincroniza barriers con RELEASE_MEM+WAIT_REG_MEM; `RADV_XCLIPSE_NOBINNING` cuelga siempre (el binning es frágil) | DB/CB clean y sin `QU_STALLED_ON_EOP_DONE`: si hubo un EOP, el pipeline lo procesó; falta saber qué paquete exacto |
| H2 | **Solape entre CS consecutivos del mismo anillo**: amdgpu no espera al CS anterior y el preámbulo sin esperas (`initial_preamble_cs`) no hace partial flush; el GCR (GL2 INV/WB) o el context-init (632 regs + `CP_PERFMON_CNTL` por submit) se ejecutan con el CS anterior aún en vuelo. Lo tapa la espera idle | Media | El CS colgado arranca justo tras 2339 con preámbulo no drenante; la espera idle es el efecto más fuerte de `hang` | En producción (CB encadenados, 1 preámbulo por submit) también cuelga; 2339 era minúsculo (64 B) y ya había terminado (user fence) |
| H3 | **Visibilidad/coherencia del fence**: el `RELEASE_MEM` (DST_SEL=MEM) escribe el valor en DRAM pero el `WAIT_REG_MEM` del ME lee una línea vieja de GL2 (p. ej. la limpieza por PFP del `gfx9_fence` al empezar el CB), o al revés; depende de desalojos → aleatorio | Media-baja | Encaja con "CP espera sin causa visible" y con la aleatoriedad; políticas de caché del 940 ya dieron problemas (p69/p71f, MTYPE) | `hang` no añade ningún flush/invalidación L2, solo cambia timing; se decide con el volcado de memoria (abajo) |
| H4 | Solape **entre colas** (compute de DXVK como transfer ↔ GFX) o con trabajo de otros procesos en el anillo GFX compartido | Baja | La espera idle también serializa compute/GFX; otras apps usan la GPU en paralelo; `RESET` sin `GUILTY` | Compute ocioso en el cuelgue, la dependencia 6:28 se cumplió; `hang` no cambia a otros procesos y aun así lo arregla; sgpu quizá no marca GUILTY |
| H5 | Gestión de energía (IFPO/power gating) durante una espera del CP | Baja | SoC móvil; Quasar ya necesita un guard IFPO (`CP_PERFMON_CNTL`) | `hang` crea **más** huecos ociosos y no cuelga |
| H6 | Shaders de caché de disco antigua/corrupta (`hang` recompila) | Muy baja | Efecto 6 de la tabla | En el cuelgue no hay ondas; la caché va por build-id |
| — | Timeline/syncobj/semáforos | **Rechazada** | — | El FAULT es el guard de 5 s sobre un CS realmente colgado; todas las esperas tenían el fence señalado |
| — | Chaining de IB | **Rechazada** | — | diag7 (1 CB por ioctl) cuelga; el CB colgado cabe en un IB |
| — | Preámbulo reenviado en cada CS como causa directa | **Muy baja** | — | El CP está en IB1 (no en el IB2 de gfx_init); producción con un solo preámbulo por submit también cuelga |
| — | Reutilización de BOs/IB/upload antes de terminar | **Muy baja** | — | Sin eventos de lifetime antes del fallo; caches de IB del winsys son código muerto (doc del compañero); una carrera de datos corrompería, no pararía el CP |
| — | Mutex / multihilo de submit | **Rechazada** | — | Un solo hilo de submit |
| — | user fence, WAIT_AVAILABLE, timeouts, VOPD, delay_alu, vertex prolog, descriptorBuffer, BCn, memoria | Ya descartadas por el compañero | — | Ver PORT_STATUS / memory-sync-investigation |

## 4. Pruebas propuestas (mínimas; una variable por ejecución)

Criterio de "pasa": **≥ 5 min** del mismo tramo de GTA SA (≈ 3× el peor caso observado, 110 s) sin
`STALL`/`FAULT`/`DEVICE_LOST`, `GTO_S` sin subir; anotar FPS. Repetir la que pase. Mantener
`QUASAR_DIAG` activo (por defecto) y `SINGLE_CS` por defecto, igual que el diag7 que falló. Comprobar
en logcat `SUBMIT_CONTROL … hang_flag=` y, con diag8, `DIAG8_CONTROL …`.

| Prueba | Binario | Variables de entorno en GameNative | Qué conserva de `hang` | Si pasa | Si cuelga |
| --- | --- | --- | --- | --- | --- |
| **B** (primera, ya posible) | diag7 actual o diag8 | `RADV_DEBUG=syncshaders` | solo partial flush tras cada draw/dispatch | H1 (carrera intra-CB) muy apoyada | descarta syncshaders sola |
| **A** | diag8 | ninguna | nada (control) | (no se espera) | volcado `STALL_IB/PKT/OPS` + `BPMD stall`: identifica el paquete y si el valor esperado ya está en memoria (H1 vs H3) |
| **C** | diag8 | `QUASAR_DIAG_WAIT_IDLE=1` | solo espera CPU idle tras cada CS (+mutex) | H2/H4 (solape entre CS/colas) | descarta la espera |
| **D** | diag8 | `RADV_DEBUG=hang` `QUASAR_DIAG_HANG_NOWAIT=1` `QUASAR_DIAG_HANG_NOSYNC=1` | solo breadcrumbs (`WRITE_DATA WR_CONFIRM` + NOP), batch=1, recompilación | serialización del ME por escrituras confirmadas | el volcado muestra `now=` del último breadcrumb → posición del ME dentro del IB |
| **E** | diag8 | `QUASAR_DIAG_FULL_FLUSH_PREAMBLE=1` | drenado CS/VS/PS + invalidación al inicio de cada CS, en la GPU, sin espera CPU | H2 en el mismo anillo, con una corrección asíncrona candidata | descarta H2 de mismo anillo |

Opcionales (refinan según resultado):

- Si B pasa: `RADV_DEBUG=fullsync` (syncshaders + flush CB/DB/L2 con EOP+WAIT tras cada draw).
  Si fullsync **vuelve** a colgar (o antes) → el punto frágil es `RELEASE_MEM`→`WAIT_REG_MEM`.
  Variante existente más fina: `RADV_XCLIPSE_PS_PARTIAL_FLUSH=1` (solo PS partial flush tras draw).
- `RADV_XCLIPSE_FORCE_FB_FLUSH=1` (existe en producción): añade un flush+wait de framebuffer tras
  cada draw. Si el cuelgue llega mucho antes, apoya H1/H3 (el par EOP/WAIT es el frágil).
- Confusor H6: control sin `hang` con `MESA_SHADER_CACHE_DISABLE=true` solo si D pasa.

Orden recomendado: **B** (no requiere compilar) → **A** (si no hay ya un volcado diag8) → **C** →
**D** → **E**. Cualquier ejecución diag8 que cuelgue deja el volcado del IB, así que ninguna se pierde.

Lectura combinada:

| B | C | D | E | Conclusión |
| --- | --- | --- | --- | --- |
| pasa | — | — | — | H1: carrera intra-CB; fix candidato: partial flush dirigido (antes de eventos TS de barrier / tras meta) solo en 940, medir FPS |
| falla | pasa | falla | pasa | H2: solape entre CS del mismo anillo; fix candidato: preámbulo drenante en 940 (asíncrono) |
| falla | pasa | falla | falla | H4/timing CPU o entre colas; no promover espera idle como fix |
| falla | falla | pasa | — | ME/escrituras confirmadas; buscar el paquete con el `now=` del breadcrumb |
| falla | falla | falla | falla | Combinación: probar pares (B+C) y usar el volcado |

## 5. Parche diag8-hangsplit (rama nueva; luego commiteado como 30fc59b y probado en A y C)

- Repo: `C:\Users\marik\qbuild\mesa-0017`, rama **`diag8-hangsplit`** creada desde `06392f3`
  (diag7-split). Cambios sin commitear en el árbol de trabajo + copia del parche en
  `C:\Users\marik\qbuild\mesa-0017\quasar-diag8\diag8-hangsplit.patch` (`git apply` sobre 06392f3).
- **No compilado** (según lo pedido); revisado para compilar con los includes existentes.
- Producción/master intactas; el banner pasa a `READY version=diag8-hangsplit`.

| Archivo | Cambio |
| --- | --- |
| `src/amd/vulkan/radv_device.c` | `QUASAR_DIAG_HANG_NOSYNC=1`: con `RADV_DEBUG=hang` no activa `SYNC_SHADERS` implícito |
| `src/amd/vulkan/radv_queue.c` | `radv_quasar_diag8_flags()` (solo pci 0x73a0 + QUASAR_DIAG, leído una vez, línea `DIAG8_CONTROL`): `QUASAR_DIAG_HANG_NOWAIT=1` salta `radv_check_gpu_hangs`; `QUASAR_DIAG_WAIT_IDLE=1` hace solo `ctx_wait_idle` (1 s, resultado ignorado, bajo `trace_mtx`); `QUASAR_DIAG_FULL_FLUSH_PREAMBLE=1` usa el preámbulo full-flush en todos los CS |
| `src/amd/vulkan/winsys/amdgpu/radv_amdgpu_diag.c` | En el primer `STALL` (≈2 s, antes del timeout del kernel) y en `FORENSIC`: vuelca el preámbulo y el IB del CS colgado (`STALL_IB_DW`, 32 dwords/línea), la secuencia de opcodes (`STALL_OPS`) y cada `WAIT_REG_MEM`/`RELEASE_MEM`/`WRITE_DATA`/`EVENT_WRITE`/`ACQUIRE_MEM`/`DMA_DATA`/`INDIRECT_BUFFER` (`STALL_PKT`) con el valor que el CPU ve **ahora** en esa dirección (`now=`); además un `BPMD tag=stall` (CP_RB0_RPTR/WPTR, CP_BUSY_STAT, CP_CSF_STAT, CP_ME_CNTL, GCR_CMD_STATUS, UTCL1/GCVM, RLC). Máximo 6 volcados por proceso. `QUASAR_DIAG_IB_DUMP=0` y `QUASAR_DIAG_BPMD_STALL=0` los desactivan |
| `src/util/quasar_diag.c` | `QUASAR_DIAG_VERSION "diag8-hangsplit"` |

Cómo leer el volcado:

- `WAIT_REG_MEM … ref=X now=X` con el ME aún ocupado → el valor llegó a memoria pero el ME no lo ve:
  **H3 (coherencia/visibilidad)**. Siguiente paso: escribir el fence con `EOP_DST_SEL_TC_L2` o
  ponerlo en un BO GL2_BYPASS (knob opcional, no incluido aún).
- `now` = valor anterior (p. ej. `ref=5 now=4`) y el `RELEASE_MEM` correspondiente (mismo `addr`,
  `data=5`) aparece justo antes → el evento TS/EOP **no llegó**: **H1 (evento perdido)**; el `event=`
  dice qué tipo (0x14 CACHE_FLUSH_AND_INV_TS, 0x2d FLUSH_AND_INV_CB_DATA_TS, 0x2b
  FLUSH_AND_INV_DB_DATA_TS, 0x28 BOTTOM_OF_PIPE_TS). En `EVENT_WRITE`: 0x07/0x0f/0x10 = CS/VS/PS
  partial flush, 0x24 VGT_FLUSH, 0x2c DB_META; 0x2e/0x31 = CB_META/CB_PIXEL_DATA (estos dos los
  emite Quasar tras cada draw en el 940, `radv_after_draw`).
- Ambigüedad: con contador de fence `k`, `now=k` puede ser "atascado en la espera k sin verlo" o
  "atascado en k+1 con el EOP k+1 perdido". La prueba D (breadcrumbs, `now=` del `primary_id`) o el
  RPTR del BPMD ayudan a desempatar.
- `WAIT_REG_MEM func=5 ref=0x80000000` → copia de query con WAIT (ZPASS_DONE del DB estilo GFX11).

Riesgos: solo lectura de memoria ya mapeada por el CPU bajo el lock del recorder (el BO no puede
destruirse mientras está en la tabla); el BPMD en STALL hace la misma consulta que ya se hacía a
0,5/8 s. `WAIT_IDLE`/`FULL_FLUSH_PREAMBLE` cambian rendimiento; son diagnóstico, no fix.

## 6. Lo que no hay que repetir

Del trabajo previo (PORT_STATUS, memory-sync-investigation, memsync-diag3…6, submit-batching,
gta-diag1/2, 0018–0022): WAIT_AVAILABLE (avail) y UF0 (sin user fence) **fallan**; timeouts mayores
no se usan; VOPD (0020), delay_alu (0021) y vertex prolog/GPL (0022) son fixes reales pero no del
cuelgue; descriptorBuffer=0/opaque no lo arreglan; pool BCn/descriptores (0019) corregidos; caches de
IB del winsys son código muerto; batch=1 solo (diag7) **falla** (este análisis). Cuphead/GTA pasan
con diag6 (= hang,noumr) en S926B, igual que GTA con `RADV_DEBUG=hang` en S721B.

## 7. Límites

- Sin posición del CP dentro del IB: el kernel no permite leer CP_IB1_*; el volcado diag8 lo
  aproxima. Registros globales: no atribuyen culpa por sí solos.
- Una sola captura instrumentada del fallo en S721B; los tiempos (31 s / 54 s) no son controlados.
- §0–§6 se escribieron antes de las pruebas; los resultados de las pruebas, en §8, sustituyen a las
  probabilidades de §3: H1 confirmada; H2 y H3 descartadas.
- Logs privados: este documento solo cita líneas QUASAR_DIAG/DXVK/RADV del proceso del juego.

## 8. Resultados de las pruebas B, A y C (S721B, GTA SA, GameNative)

Fuentes (solo líneas QUASAR_DIAG del proceso del juego), en `data/devices/SM-S721B/2026-10-04-gtasa/`:
`diag8-stall-dump.txt` (A, pid 16744) y `diag8-testC-dump.txt` (C, pid 21678). Una variable por
ejecución, memoria auto.

| Prueba | Binario / variables | Resultado | Contadores del kernel |
| --- | --- | --- | --- |
| B | diag7 + `RADV_DEBUG=syncshaders` | **PASA**: 4,5 min, 38 325 CS GFX + 482 compute, 0 STALL/FAULT, 26 fps | GTO_S 3→3, GHG_S 4→4 |
| A | diag8, sin variables (`DIAG8_CONTROL` todo a 0) | STALL a los 39 s (seq 3260), FAULT `sync.materialize` ETIME a 5,12 s, DEVICE_LOST | GTO_S 3→4 |
| C | diag8 + `QUASAR_DIAG_WAIT_IDLE=1` | 14 STALL en 3,5 min; congelación de 5–10 s a 0 fps y luego sigue; sin FAULT ni DEVICE_LOST | **GTO_S 4→18**, GHG_S 5→19 |

### 8.1 Qué espera el ME (prueba A, MEDIDO + decodificado)

El CS colgado (seq 3260) es preámbulo inicial + IB de 504 dwords. Cola del IB decodificada:

```
379 DRAW_INDEX_AUTO 3 vértices                (draw meta: rectángulo 16x16, NGG)
382 DMA_DATA prefetch L2 (160 B)
389 EVENT_WRITE 0x2e FLUSH_AND_INV_CB_META       } emitidos por Quasar tras cada draw en el 940
391 EVENT_WRITE 0x31 FLUSH_AND_INV_CB_PIXEL_DATA }
393-420 SET_SH_REG del compute siguiente
427 RELEASE_MEM ev=0x14 CACHE_FLUSH_AND_INV_TS  GCR=GLV_INV|GL1_INV|SEQ  DST_SEL=MEM INT_SEL=3 DATA_SEL=1
    addr=0xffff800000438000 data=0x73                                   now=0x72
435 WAIT_REG_MEM func=EQUAL mem engine=ME addr=…438000 ref=0x73 mask=0xffffffff poll=4   now=0x72
442 DISPATCH_DIRECT 8x8x1                      (compute meta)
447 DMA_DATA prefetch; 454/461 DMA_DATA copias L2→L2 de 400 B; 468 DMA_DATA de 0 bytes con CP_SYNC
475 PFP_SYNC_ME
477 RELEASE_MEM ev=0x14  GCR=GLM_WB|GLM_INV|GLV_INV|GL1_INV|GL2_INV|GL2_WB|SEQ  data=0x74   now=0x72
485 WAIT_REG_MEM EQUAL ref=0x74 mask=0xffffffff                          now=0x72
492 ACQUIRE_MEM gcr=0x10080 (K$)
```

- `0xffff800000438000` es el `gfx9_fence_va` del command buffer (offset 0 de su upload BO). Al
  empezar el CB, el PFP lo pone a 0 (`WRITE_DATA` en dw0). Cada flush CB/DB incrementa el contador y
  emite `RELEASE_MEM` + `WAIT_REG_MEM == n` (`radv_cs.c`, rama GFX10_3).
- **`now=0x72`**: es el valor de la ejecución anterior de este CB. Ni siquiera la puesta a 0 del PFP
  es visible desde la CPU (GL2 retiene las escrituras del CP), así que `now` no prueba por sí solo
  lo que hay en GL2. Lo decisivo es que **el ME tampoco ve el valor**: está en el mismo estado en el
  STALL (+2,6 s) y en el FAULT (+5,1 s).
- BPMD tomado en el STALL, antes del timeout: `GCR_CMD_STATUS` = control 0x10300
  (GLV_INV|GL1_INV|SEQ), src=1. Coincide exactamente con el GCR de release del TS 0x73. Por tanto el
  evento 0x73 llegó al final del pipe y ejecutó su GCR; como no lleva GL2_WB, su dato puede estar
  solo en GL2. Lo más probable es que **el ME esté en el `WAIT` de 0x74**, el flush de fin de command
  buffer (`radv_EndCommandBuffer`: `radv_cp_dma_wait_for_idle` + flush CB/DB/L2), cuyo GCR no llegó a
  ejecutarse. No se puede descartar del todo 0x73. En ambos casos un `RELEASE_MEM` TS no completa su
  escritura.
- Resto del BPMD: CP_RB0_RPTR=0xa39 < WPTR (anillo con trabajo detrás); CP_BUSY_STAT=GFX_CONTEXT_BUSY;
  RLC_GPM_STAT con GFX encendida y con reloj, sin transición de power gating ni PG_ERROR;
  UTCL1/GCVM sin error; GPF sin cambios.

### 8.2 Prueba C: quién desbloquea la espera y qué hace WAIT_IDLE

- Cada uno de los 14 STALL va seguido, unos 3 s después (≈5 s desde el inicio del CS), de
  `KERNEL_GPU_INFO_CHANGED` con **GTO_S+1 y GHG_S+1**. Desde el segundo STALL, `STALL_CTX` marca
  `flags=0x1 RESET`. **El que desbloquea es el kernel**: timeout de job de 5 s → reset de GPU → los
  fences pendientes se fuerzan a señalados. No es una escritura que llega tarde ni un productor en
  otra cola: la cola de compute estaba ociosa y el CS colgado no tenía esperas.
- **Qué hace `QUASAR_DIAG_WAIT_IDLE=1`** (diag8, `radv_queue.c`): tras cada ioctl CS llama a
  `ctx_wait_idle`, que es `amdgpu_cs_query_fence_status` sobre el último fence de ese anillo con
  **timeout de 1 s**. Si vence, devuelve `false`; diag8 solo anota `diag8.wait_idle idle=0` y sigue,
  sin reintentar ni cambiar el resultado. Con la GPU colgada, cada submit posterior pierde 1 s, y la
  espera del present (`sync.materialize`, guard de 5 s) empieza segundos más tarde. Cuando por fin
  espera, el kernel ya hizo el reset y señaló los fences → no hay ETIME → no hay DEVICE_LOST. sgpu no
  marca el contexto como GUILTY (solo RESET), así que los CS siguientes se aceptan y el juego sigue
  tras perder 5–10 s de frames.
- En A, el guard empezó ~0,5 ms después del CS colgado y venció a 5,12 s, unos milisegundos antes de
  que el kernel terminara el reset → ETIME → `vkQueueSubmit` falla → DEVICE_LOST. **C solo cambia
  quién gana la carrera entre el guard de 5 s y el TDR de 5 s; el cuelgue de GPU sigue ocurriendo**,
  y con más frecuencia que en A.
- Comparación de `now=`: en todos los volcados `now` ≠ `ref`, nunca igual.

  | Volcado | Fence | ref esperados | now |
  | --- | --- | --- | --- |
  | A seq 3260 | …438000 | 0x73, 0x74 | 0x72 |
  | C seq 2300 | …42c000 | 0x43 | 0x0 |
  | C seq 2601 | …43c000 | 0x70, 0x71 | 0x0 |
  | C seq 2885 | …43c000 | 0x73 | 0x72 |
  | C seq 6176 | …424000 | 0x16, 0x17 | 0x15 |
  | C seq 6183 | …414000 | 0x58, 0x59 | 0x0 |
  | C seq 6692 | …424000 | 0x18…0x1a | 0x15 |

  `now` es la puesta a 0 del PFP o el último valor de una ejecución anterior. En ningún caso se ve
  el valor esperado.
- **Dato nuevo clave**: los CS 2300 y 2885 de C **no tienen ningún draw ni dispatch**. Su IB es
  `WRITE_DATA` (limpieza del fence) → 1–2 copias CP-DMA L2→L2 → `DMA_DATA` de 0 bytes con CP_SYNC →
  `PFP_SYNC_ME` → `RELEASE_MEM CACHE_FLUSH_AND_INV_TS` (con GL2 WB/INV) → `WAIT_REG_MEM`. Ahí el ME
  solo puede estar en ese `WAIT`. En el BPMD de C-2300 el último GCR (control 0x1c3f1, src=2) **no**
  coincide con el GCR de release de ese TS: **el evento ni siquiera llegó a su etapa de release**.
- Todos los IB colgados contienen la secuencia de fin de command buffer
  (CP-DMA → CP_SYNC → PFP_SYNC_ME → TS + WAIT), y en dos de ellos es lo único que hay.

### 8.3 Conclusiones

1. **Qué se espera**: el ME espera en `WAIT_REG_MEM` (EQUAL, ref = n, máscara 0xffffffff) el
   `gfx9_fence` del command buffer.
2. **Quién debía escribirlo**: el `RELEASE_MEM` del evento TS `CACHE_FLUSH_AND_INV_TS` (DATA_SEL=valor
   de 32 bits, INT_SEL=enviar el dato tras la confirmación de escritura) de
   `gfx10_cs_emit_cache_flush`, llamado desde `radv_emit_cache_flush`. Hay dos usos:
   - flush CB/DB de un barrier entre un draw meta y un dispatch meta;
   - flush de fin de command buffer de `radv_EndCommandBuffer`, tras copias CP-DMA. Es el confirmado
     en C-2300/2885 y el probable en A.
3. **¿Valor en memoria?** No. Y no es un problema de visibilidad: en C-2300 el GCR de release del TS
   ni siquiera se ejecutó, y en todos los casos el ME sigue esperando hasta el reset. **Hipótesis 1
   (el evento/fence nunca se completa) confirmada; hipótesis 3 descartada.** La hipótesis 2 (solape
   entre CS) queda **descartada** por C: con la GPU ociosa entre CS el fallo es más frecuente.
4. **Por qué `syncshaders` lo evita también en CB sin draws** (INFERIDO): los CB solo con CP-DMA son
   idénticos byte a byte con y sin `syncshaders`, y aun así B no tuvo ningún STALL en 38 k CS. La
   pérdida del evento tiene que depender de un estado que dejan draws o dispatch anteriores con
   ondas en vuelo cuando el CP emite eventos (TS, o los `FLUSH_AND_INV_CB_META`/`CB_PIXEL_DATA` que
   Quasar emite tras cada draw). El drenado tras cada draw/dispatch impide que ese estado aparezca.
   La causa física exacta no está demostrada; lo demostrado es qué la evita.

## 9. Arreglo mínimo de producción: rama `fix-hang-940`

- Repo `C:\Users\marik\qbuild\mesa-0017`, rama **`fix-hang-940`** creada desde **2d00635** (producción
  0022, sin diag). Cambios sin commitear; copia en
  `C:\Users\marik\qbuild\mesa-0017\quasar-fix-hang-940\fix-hang-940.patch`. **No compilado.**
- Archivos: `radv_cmd_buffer.h` (+1 flag), `radv_cmd_buffer.c` (selector + 2 puntos de uso),
  `radv_cs.c` (drenado opcional antes del TS). Solo actúa si `xclipse_model == AC_XCLIPSE_940`.

| `RADV_XCLIPSE_HANG_WA` (o propiedad `debug.radv_xclipse_hang_wa`) | Efecto en el 940 |
| --- | --- |
| sin definir / `1` (**por defecto**) | Mismo código que `RADV_DEBUG=syncshaders`: VS+PS partial flush tras cada draw (incluidos meta) y CS partial flush tras cada dispatch (`radv_cmd_buffer_after_draw`). Es exactamente lo validado en B |
| `2` | Solo VS/PS/CS partial flush justo antes de cada `RELEASE_MEM` TS de flush CB/DB (`RADV_CMD_FLAG_XCLIPSE_DRAIN_BEFORE_TS` en `radv_emit_cache_flush` → `gfx10_cs_emit_cache_flush`). Candidato barato, **sin validar** |
| `3` | Ambos |
| `0` | Desactivado (control: debe reproducir el cuelgue) |

Por qué es mínimo: no toca la detección de GPU, timeouts, guards, el formato de paquetes de otros
chips ni la ruta GFX11/PWS. Reutiliza la ruta de flush existente de RADV (la misma que usa
`syncshaders`), limitada al 940. Escribe una línea en stderr con el modo efectivo.

Por qué el modo 1 y no el 2 por defecto: el 2 solo drena dentro del CB justo antes del TS. En C,
los CB colgados sin draws empezaban con la GPU ociosa, así que ahí el drenado no hace nada. Si la
causa viene de draws anteriores (punto 4 de §8.3), el modo 2 no la cubre. El modo 1 es la única
configuración probada.

Riesgo de rendimiento:
- **Modo 1**: serializa cada draw y cada dispatch (el siguiente no se solapa con el VS/PS del
  anterior). En escenas limitadas por GPU con muchos draws pequeños (D3D9: miles por frame) puede
  costar varios ms por frame. GTA SA se mantuvo en 26 fps, pero ese es su límite, así que el coste
  real no está medido. Además, B se validó con diag7 (un CB por ioctl); producción encadena los CB,
  así que hay que revalidar en producción.
- **Modo 2**: prácticamente gratis. Un flush CB/DB ya espera a que el pipeline entero termine
  (TS + WAIT); el drenado solo adelanta esa espera unos paquetes.

Validación propuesta (en orden):
1. Producción + fix, sin variables: GTA SA ≥10 min y Cuphead. Comprobar que no hay DEVICE_LOST, que
   `gpu_info` GTO_S no sube y medir FPS y % GPU.
2. Mismo binario con `RADV_XCLIPSE_HANG_WA=0` → debe colgarse (contraprueba).
3. Mismo binario con `RADV_XCLIPSE_HANG_WA=2` ≥10 min. Si pasa en GTA y Cuphead, cambiar el valor
   por defecto a 2 (en `radv_xclipse_hang_wa`) por rendimiento.
4. Regresiones habituales: 220/220, AHB 14/14, memoria 256 MiB, compute.

No se propone como arreglo: espera idle por CPU (C), subir el guard de 5 s ni ocultar el reset del
kernel. Eso solo convierte el DEVICE_LOST en congelaciones de 5–10 s con frames perdidos.

## Actualización 2026-10-03 — Cuphead en SM-S926B

Paso 1 de la validación, en parte: el paquete visual5 (producción 0022 + 0023 + 0024, sin
diag6 ni variables, modo 1 por defecto) jugó unos 6 min de Cuphead en el SM-S926B sin
DEVICE_LOST. `gpu_info` GTO_S siguió en 0 y GHG_S/GPF_S sin cambios. FPS y % de GPU no
medidos. Pasos 2 y 3 (modo 0 como contraprueba y modo 2 por rendimiento) siguen pendientes
en el Cuphead. [Resultados](../../data/devices/SM-S926B/2026-10-03-cuphead-bcn-layer-14/RESULTS.md).
