# Mesa 27 refresh — 30 October 2026

The vendored base moves from `3c51dc0c602d6370e18ac1bfe7e6f6c68416fbbf`
(26.3.0-devel) to
[`1c3e49ad4118ad03836b2c8e5c1b6ac949b08dc2`](https://gitlab.freedesktop.org/mesa/mesa/-/commit/1c3e49ad4118ad03836b2c8e5c1b6ac949b08dc2)
(27.0.0-devel). The target was checked against the official Git remote and the
archive mirror. The [source manifest](../../quasar/radv-integration/vendored-mesa-refresh-20261030/source.json)
pins 13,063 inputs, the downloaded archive, cache ABI and build variants.
Historical manifests and delivered binaries retain their original identities.

## Integration

- Port command-buffer upload release to the new linear suballocators. Pressure
  release applies to CPU upload storage; GPU-only storage keeps its upstream
  lifetime. Indirect guards use the allocator's returned GPU address directly.
- Adapt the RE9 DGC mesh fallback to GPU suballocation and the new task/mesh
  userdata signature.
- Apply the Xclipse packed-color export policy to Mesa's new precomputed format
  table, preserving all four blend/alpha combinations.
- Use the new shader binary/code/debug accessors for AMD shader info and the
  optional Quasar installer diagnostics. Cache-hit code inspection/logging now
  requires `RADV_QUASAR_DUMP_ACO` or `RADV_QUASAR_INSTALL`; normal hits do not
  allocate a diagnostic code copy.
- Remove the unused `radv_bc_astc_component` helper. The live BC4/5 swizzle policy
  remains in `quasar_bc_view_mapping`. [Provenance review](../../reports/audits/quasar-current-20261030/README.md)
  records 13 → 12 cross-file spans with the same upstream/reference and candidate
  scope. This does not establish zero ancestry; notices are preserved.

The default build/verifier profile is current again. `re9-debug` and `re9-perf`
record the BC7 ASTC12, BC4/5 sharing, RGB9E5, heap and driver-ID definitions in
the manifest; the general `default` variant retains its separate policy.
See [build instructions](../../quasar/BUILDING.md) and [BCn configuration](../bcn-configuration.md).
Source freezing now inventories tracked and non-ignored Mesa additions instead
of relying only on the preceding changed-file list. It also checks the expanded
upstream restricted-directory list for local deviations.

## Validation and limits

[Build and host evidence](../../reports/mesa-refresh-20261030/README.md) records a
fresh Android API 34/AArch64 configuration, interface fixes and successful final
link, plus 4,981,600 PM4/NGG/DCC host cases, 1,024 color-policy pairs and 128
upload-reset cases. The concurrent option/cache-policy test passes.

The exact stripped RE9 Debug candidate is
`6f4bfb4798261c416823a248409fc38852862b0887123c385227ab9e37290436`.
On SM-S926B, 14 texture pairs match the delivered Mesa 26.3 Perf baseline exactly;
guards are intact and the independent Arm ASTC fixture differs by at most 1/255.
The native extension batch passes 682,298 checks and 13 GPU submissions,
including shader binary/disassembly queries, cache reload, fragment masks and
submit hints. All six GPU fault counters remain zero after both matrices.
Temperatures are recorded without battery/temperature pauses or thermal-control
changes. Lossy CPU-reference failures remain explicitly recorded.

This task builds/tests the new RE9 Debug source candidate. It does not deliver
replacement Debug/Perf ZIPs or claim a second clean rebuild, complete CTS,
optional-compiler validation, RE9 gameplay stability or FPS/stutter improvement.
The [earlier delivered pair and timing comparison](../../packages/quasar940-adrenotools/re9-debug-perf-20261030/README.md)
belongs to Mesa 26.3; it did not show a consistent GPU advantage for Perf.
The Mesa cache already chooses an application directory automatically.
`VKD3D_SHADER_CACHE_PATH` stays in the container, as requested; Wine settings
are separate from Android driver defaults.
