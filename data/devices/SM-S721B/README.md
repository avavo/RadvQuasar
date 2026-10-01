# SM-S721B Evidence

Galaxy S24 FE, `ro.hardware=s5e9945` — the same Exynos 2400 / Xclipse 940 SoC
as the SM-S926B. Since P6.9c (2026-09-27) it is the device the graphics work is
measured on; results here are recorded as SM-S721B results until confirmed on
the SM-S926B.

Identity used from P6.9c on (see each `RESULTS.md`): serial `RZCXC011D1J`,
build `samsung/r12sxeea/r12s:16/BP4A.251205.006/S721BXXSDDZG1:user/release-keys`,
ADB without root (`uid=2000(shell)`, SELinux Enforcing),
`/dev/dri/renderD128` `crw-rw-rw- root graphics`.

| Directory | Milestone | Result |
| --- | --- | --- |
| [`2026-09-27-p69c-01/`](2026-09-27-p69c-01/RESULTS.md) | P6.9c | Samsung `CVC_*` block uninitialized — cause of the P6.2–P6.9 triangle variability; 143/143 with the fix |
| [`2026-09-27-p69d-01/`](2026-09-27-p69d-01/RESULTS.md) | P6.9d | CVC init on by default; non-constant color broken; compute regression check |
| [`2026-09-27-p69e-01/`](2026-09-27-p69e-01/README.md) | P6.9e | Raw data of the heap and color-export investigation |
| [`2026-09-27-p69f-01/`](2026-09-27-p69f-01/RESULTS.md) | P6.9f | Preamble heap overflow fixed; color identical to stock |
| [`2026-09-28-p70-level1/`](2026-09-28-p70-level1/RESULTS.md) | P7.0 | Level 1: 210/220 scene results identical to stock |
| [`2026-09-29-level2-gamenative/`](2026-09-29-level2-gamenative/RESULTS.md) | P7.1, P7.1b | Level 2: DX9–DX12, Vulkan, OpenGL on screen in GameNative; honest BC caps; 32-bit memory slowdown |
| [`2026-09-29-level2-probes/`](2026-09-29-level2-probes/) | P7.1 | AHardwareBuffer / dma-buf probes, stock (`vk_system_*`) and ICD (`vk_hal_*`) |
| `2026-09-29-level2-ludashi/` | P7.1 | Winlator Ludashi Wine logs (the test closes in `vkGetPhysicalDeviceSurfaceFormatsKHR` with the stock driver too) |

Full device logcats are not included: they carry activity from other apps.

## Pre-bring-up metadata (2026-09-06)

`build-properties.txt`, `firmware-and-gpu.txt` and `hashes.txt` (committed
2026-09-06) are sanitized metadata derived from supplied device logs and probe
output. They intentionally do not contain vendor libraries, firmware,
raw memory, command buffers, credentials or unreviewed dumps. The original
archive remains outside Git; each file names its local source.

A future device capture should record model, build, kernel, exact GPU
revision, firmware versions, SELinux state, root context, commands, raw
output, and a safety/recovery note.
