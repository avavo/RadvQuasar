# RE9 Debug / Perf — delivery and native comparison, 30 October 2026

These delivered ZIPs use Mesa **26.3.0-devel**, upstream
`3c51dc0c602d6370e18ac1bfe7e6f6c68416fbbf`, and the RE9 integration through
`bc9a827cf` plus the then-uncommitted build-default driver-ID change.
[Delivery identities](delivery.json) preserve source-file/patch hashes and the
measured comparison. The current Mesa 27 refresh is a separate source candidate;
these package hashes and measurements do not change with it.

| Artifact | SHA-256 |
| --- | --- |
| Quasar-RE9-Debug-20261030.zip | `20227ddadfa6062892cece5e80c89b6eef75c0d3b0c6e1c1cf8fbe26e24df074d4` |
| Debug library | `70864809aa56d0337afb93326e4be05c6d4a86722d5feed094fcfbfe97a26fad` |
| Quasar-RE9-Perf-20261030.zip | `94355d94ad51832f0151a83d7a39f4436dbfb3d884d963be55eba1ec8c69463b` |
| Perf library | `1a0dcffe7b510d33d79e216b7f31a4bedc9d9f1b56ac70bb1c0b7a58eb2be58c` |

Both use BC7 ASTC-only 12×12 for eligible 2D images, compatible BC4/5 shared
storage, unsigned BC6H RGB9E5, a reported 2048 MiB heap and RADV driver identity.
Debug is O2 with memory logging on by default; Perf is O3 with it off. Debug still
uses `b_ndebug=true`; the name does not imply all Mesa assertions are enabled.
Lossy conversion remains experimental. Fourteen native image pairs are identical
between these libraries, with intact guards; an independent Arm ASTC fixture
agrees within 1/255. Lossy CPU-reference FAIL results are not relabelled as exact
quality passes. Six GPU fault counters have no increase. Game stability and FPS
were not tested in that validation.

## Measured comparison of these exact binaries

54 native runs on SM-S926B, game closed: six excluded warmups, followed by
16 measured runs per workload, eight per driver. Order is ABBA repeated four
times, giving eight balanced pairs. Clocks were observed, not fixed. Temperatures
were recorded without temperature/battery pauses or Android thermal changes.

| Workload, median | Debug | Perf | Perf faster pairs |
| --- | ---: | ---: | ---: |
| BC7 upload, GPU ms per operation | 1.7642 | 1.6882 | 5/8 |
| 256 draws, GPU ms total | 0.3348 | 0.3210 | 4/8 |
| Allocate/free 16 MiB device local, CPU us | 1187 | 999 | 6/8 |
| Allocate/free 64 MiB device local, CPU us | 7389 | 6418.5 | 5/8 |

CPU allocation showed a lower median with overlapping ranges. The roughly 4%
GPU median difference is inconsistent across pairs; it demonstrates neither a
stable GPU benefit nor a game FPS improvement. O2/O3 and logging changed together,
so the result does not isolate the cost of logging. No FastSubmit driver or
claimed frame-time saving is supported by this comparison.

## Cache and container

Mesa already selects a writable application directory in order: XDG_CACHE_HOME,
HOME/.cache, TMPDIR, then the library directory. Explicit Mesa directory options
still take priority. Native tests confirmed persistent files and cache hits
without Mesa cache enable/path overrides. Warm upload preparation medians were
3.970 ms Debug / 3.666 ms Perf; this is process preparation, not a game frame.
Switching driver variants can change the cache identity.

The user chose to keep the Windows vkd3d cache path visible in the container:

```ini
WRAPPER_EMULATE_BCN=0
DISABLE_BCN_COMPUTE=1
VKD3D_SHADER_CACHE_PATH=/storage/emulated/0/Games/vkd3d-re9
```

The Android driver cannot safely set Wine's Windows environment. No registry
change was made; the vkd3d cache was not exercised by the native comparison.
RADV ID is intended for this Wrapper configuration; use `auto` or `samsung`
for apps whose BCn layer needs the Samsung identity. FEX/Wine/vkd3d settings
remain outside the GPU driver. See [BCn configuration](../../../docs/bcn-configuration.md).

The ZIPs and variable guide were copied to phone Download with hashes verified;
this record does not establish launcher selection. Binaries and private logs
remain local. Original notices are retained.
