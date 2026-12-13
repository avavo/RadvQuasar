# DXVK 3.2.1 / VKD3D-Proton 3.2 capability probes

Probes ran on 13 December 2026 on a Galaxy S24+ (SM-S926B, Xclipse 940). Full
probe logs are stored in this directory.

The Quasar library loaded by the probes was `vulkan.quasar.so` from the
v0.4.9M package, SHA-256
`e9bad6bb2494c8a06f9be8825e717ddd2bd0677e5107ade0372498a51f4efad3`.

## Results

| Queried path | DXVK 3.2.1 | VKD3D-Proton 3.2 | Notes |
| --- | --- | --- | --- |
| Quasar v0.4.9M RADV, `QUASAR_BCN=1` | PASS | PASS | Device API 1.4.370; 256-byte push constants; 8 GiB heap; required features/extensions present. |
| Quasar v0.4.9M RADV, `QUASAR_RAM=1` | PASS | PASS | Same Vulkan capabilities; 2 GiB heap in the RAM profile. |
| System `libvulkan.so` with BCnShim v1.0.12 mounted | FAIL | FAIL | Wrapper reports Vulkan 1.3.304, 128-byte push constants and omits `VK_KHR_load_store_op_none`, `VK_KHR_maintenance5`, `VK_KHR_maintenance6` and `VK_EXT_descriptor_heap`. |

`loader_api_version` is the version offered by the loader. Use
`device.0.api_version` for the version reported by the device. The probe does
not inject extensions or modify properties.

## Evidence and scope

- `quasar_bcn_1_m.txt` and `quasar_ram_1_m.txt`: direct HAL queries against
  `vulkan.quasar.so` extracted from the v0.4.9M package. Both meet the recorded
  minimum DXVK and VKD3D gates.
- `bcnshim_default.txt`: query through the system `libvulkan.so` while BCnShim
  was mounted with no Quasar selectors. It records the Wrapper limits,
  extensions and failed gates.
- `quasar_bcn_1_queues_m.txt` and `quasar_ram_1_queues_m.txt`: Vulkan submit
  and readback on all four queues with `parity_probe=PASS`; observed heaps are
  8 GiB and 2 GiB respectively.
- Files without the `_m` suffix preserve an earlier measurement on the
  pre-v0.4.9M package.

The probes are [`vk-dxvk-vkd3d-capabilities.c`](../../../../quasar/tools/vk-dxvk-vkd3d-capabilities.c)
and [`vk-parity-probe.c`](../../../../quasar/tools/vk-parity-probe.c). The
first compares device requirements for the pinned versions; it does not run
DXVK, VKD3D, CTS, a game or presentation. Queue probes do not replace game
tests.

Post-query telemetry was 37.5 °C battery and 43 °C G3D sensor. Temperatures
were recorded as evidence; the test runner does not stop automatically due to
battery or GPU temperature.

The user supplied `BCnShim-v1.0.12.zip`; it contains the wrapper binary but no
source. Do not advertise an extension or limit through the Shim unless its
forwarding and behavior have been validated. To use the profile that passed
these capability gates, set `QUASAR_BCN=1` in the Winlator game profile before
Vulkan initialization. `QUASAR_RAM=1` also passed the gates but selects the
2 GiB reported heap.
