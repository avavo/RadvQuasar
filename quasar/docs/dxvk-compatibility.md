# DXVK and VKD3D capability evidence

The v0.4.9M Quasar RADV library passed the measured minimum capability gates
for DXVK 3.2.1 and VKD3D-Proton 3.2 with `QUASAR_BCN=1` and `QUASAR_RAM=1`.
The RAM profile reports a 2 GiB heap; the standard profile reports 8 GiB.

These are device-capability and queue probes, not DXVK/VKD3D runtime, CTS,
presentation or game tests. The v0.4.9S package has not yet been checked by
these probes. See the [device record](../../data/devices/SM-S926B/2026-12-13-dxvk-vkd3d-compatibility/README.md)
and [current support status](../../docs/status/STATUS.md).
