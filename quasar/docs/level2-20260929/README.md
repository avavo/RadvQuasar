# Nivel 2 — análisis previo (2026-09-29, sin teléfono)

> Resultados medidos después de este análisis:
> [`data/devices/SM-S721B/2026-09-29-level2-gamenative/RESULTS.md`](../../../data/devices/SM-S721B/2026-09-29-level2-gamenative/RESULTS.md).
> `informe-opus-wrapper-auto.md` (2026-09-30) analiza la lentitud de los juegos
> de 32 bits con memoria importada.

Dos análisis hechos por subagentes (Sonnet 5.5), solo lectura:

- `informe-wrapper.md`: cómo el Wrapper de WinXclipse carga el driver (adrenotools → HAL `HMI`),
  quién reserva las imágenes (el Wrapper, AHardwareBuffer BGRA_8888 usage 0x333), cómo llegan al
  servidor X (socket + DRI3 modifier 1255) y cómo se componen (memcpy CPU + glTexSubImage2D).
- `informe-ahb-radv.md`: soporte AHardwareBuffer de nuestro RADV, backend gralloc (fallback con
  parser Samsung medido en S22U), riesgos ordenados.
- `tools/ahb_probe.c`, `tools/vk_ahb_probe.c`: sondas por adb (sin ejecutar aún).

Nota de revisión: el informe del Wrapper cita líneas de otro árbol ("mesa-dev-20260915");
en el árbol que compilamos la importación AHB intenta primero `vk_android_get_ahb_layout`
(`radv_android.c:506-514`) y solo cae al layout por defecto si falla.
