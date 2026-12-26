# Android custom-driver packages

The latest recorded package build is **Quasar v0.4.9N**, based on Mesa
27.0.0-devel. Its manifest, build validation and ADPF change notes are in
[`vendored-mesa-v049n`](../../quasar/radv-integration/vendored-mesa-v049n/source.json),
[build record](../../quasar/radv-integration/vendored-mesa-v049n/build-validation.json)
and [implementation notes](../../quasar/radv-integration/vendored-mesa-v049n/ADPF-ASYNC.md).
The build and two-file ZIP integrity passed; device, performance and game tests
were not run for N. The exact v0.4.9M library passed recorded DXVK/VKD3D
capability probes; see the [device results](../../data/devices/SM-S926B/2026-12-13-dxvk-vkd3d-compatibility/README.md).

The October RE9 Debug/Perf delivery remains a separate historical package:
[Debug/Perf, 30 October](re9-debug-perf-20261030/README.md). Those binaries
retain Mesa 26.3 and their original hashes; they are not replaced by Mesa 27.
For current BCn selection, read the [configuration guide](../../docs/bcn-configuration.md).

Earlier experimental delivery: [BC7 memory candidate](quasar4-bc7-memory-preference-20261020/README.md),
20 October. It resolves an explicit option conflict; reported game exits
remain unresolved. Historical regular delivery: [v0.4.6 MM Memory r2](quasar4-mm-memory-20261018/README.md).
The [current BCn guide](../../docs/bcn-configuration.md) describes the v0.4.9M
selectors and their dependencies. The [r2 review](../../docs/investigations/mm-memory-r2-review-20261019.md)
records the open alias and evaluator limits.
[BC4–BC7 R4 closure](../../docs/investigations/bcn-r4-20261017.md) records the completed texture work.
Check [status](../../docs/status/STATUS.md)
and [versions](../../docs/status/VERSIONS.md) before selecting a package.

Historical package directories retain their original evidence and notices.

- [0018](0018/README.md)
- [0018-diag1](0018-diag1/README.md)
- [0019](0019/README.md)
- [0019-diag2](0019-diag2/README.md)
- [0019-diag3](0019-diag3/README.md)
- [0019-diag3-avail](0019-diag3-avail/README.md)
- [0019-diag4-uf0](0019-diag4-uf0/README.md)
- [0019-diag4-uf1](0019-diag4-uf1/README.md)
- [astc1](astc1/README.md)
- [cuphead-draw1](cuphead-draw1/README.md)
- [cuphead-upload1](cuphead-upload1/README.md)
- [cuphead-upload2](cuphead-upload2/README.md)
- [extensions1](extensions1/README.md)
- [extensions2](extensions2/README.md)
- [extensions250](extensions250/README.md)
- [extensions250-r1](extensions250-r1/README.md)
- [extensions250-r2](extensions250-r2/README.md)
- [extensions3](extensions3/README.md)
- [format-p01-20261012](format-p01-20261012/README.md)
- [format-p23-20261012](format-p23-20261012/README.md)
- [geom1](geom1/README.md)
- [geom2](geom2/README.md)
- [geom3](geom3/README.md)
- [geom4](geom4/README.md)
- [geom5](geom5/README.md)
- [geom6](geom6/README.md)
- [geom7](geom7/README.md)
- [geom8](geom8/README.md)
- [perf-restored](perf-restored/README.md)
- [perf1](perf1/README.md)
- [perf2](perf2/README.md)
- [perf3](perf3/README.md)
- [perf4](perf4/README.md)
- [perf5](perf5/README.md)
- [perf6](perf6/README.md)
- [perf6-r1](perf6-r1/README.md)
- [perf6-r2](perf6-r2/README.md)
- [quasar4-array-bounds-20261015](quasar4-array-bounds-20261015/README.md)
- [quasar4-compute-perf-20261015](quasar4-compute-perf-20261015/README.md)
- [quasar4-cpu-map-20261015](quasar4-cpu-map-20261015/README.md)
- [quasar4-experimental](quasar4-experimental/README.md)
- [quasar4-integrated-20261014](quasar4-integrated-20261014/README.md)
- [quasar4-mesa-runtime-20261015](quasar4-mesa-runtime-20261015/README.md)
- [quasar4-minimal-20261014](quasar4-minimal-20261014/README.md)
- [quasar4-minimal-gpu-20261014](quasar4-minimal-gpu-20261014/README.md)
- [quasar4-own-bcn-20261015](quasar4-own-bcn-20261015/README.md)
- [quasar4-own-diag-20261014](quasar4-own-diag-20261014/README.md)
- [quasar4-owned-20261014](quasar4-owned-20261014/README.md)
- [quasar4-owned-residual-20261014](quasar4-owned-residual-20261014/README.md)
- [quasar4-parity-20261014](quasar4-parity-20261014/README.md)
- [quasar4-performance-20261015](quasar4-performance-20261015/README.md)
- [quasar4-swapchain-fix-20261015](quasar4-swapchain-fix-20261015/README.md)
- [quasar4-swapchain-usage-20261015](quasar4-swapchain-usage-20261015/README.md)
- [rdr2-diag1](rdr2-diag1/README.md)
- [rdr2-diag2](rdr2-diag2/README.md)
- [rdr2-diag3](rdr2-diag3/README.md)
- [rdr2-lt1](rdr2-lt1/README.md)
- [rdr2-lt2](rdr2-lt2/README.md)
- [rdr2-pws1](rdr2-pws1/README.md)
- [reengine-fix-r6](reengine-fix-r6/README.md)
- [reengine-fix-r7](reengine-fix-r7/README.md)
- [reengine-fix-r8](reengine-fix-r8/README.md)
- [reengine-fix-r9-magellan](reengine-fix-r9-magellan/README.md)
- [rollback29](rollback29/README.md)
- [visual1](visual1/README.md)
- [visual2](visual2/README.md)
- [visual3](visual3/README.md)
- [visual4](visual4/README.md)
- [visual5](visual5/README.md)

- [quasar4-independent-bcn-20261016](quasar4-independent-bcn-20261016/README.md)
- [quasar4-platform-20261016](quasar4-platform-20261016/README.md)
