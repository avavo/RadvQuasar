# Current status

Updated 2026-10-16. [Quasar v0.4.4](../packages/quasar940-adrenotools/quasar4-memory-throughput-20261016/README.md)
is packaged and delivered to the phone's Download directory with its ZIP hash
verified. The launcher's driver selection was preserved.

The driver uses vendored Mesa 26.3.0-devel base `3c51dc0c`, cache ABI v12.
BC4/BC5 exact uploads distribute each block across four invocations. Allocation
protection scales to physical memory, budgets share a 250 ms memory snapshot,
and command-buffer reset can release retained upload storage. A release-reset
control returns 2 MiB that v0.4.3 retained; this is not a measured game RSS saving.
The BO pool supports bounded trimming and a single retry after reclaiming
cached entries; active command-BO cache population was not observed.

BC6H/BC7 and the fragment subgroup policy retain the v0.4.3 implementations
after unsuccessful performance experiments were rejected. BC1–BC3 remain
native. Exact decoded BC4–BC7 storage remains the default; optional compressed
encoders are lossy and disabled. Shared bindings, third-party notices and
historical port provenance remain applicable.

## Validation

- 558 candidate seeded BCn fixtures paired with v0.4.3: 1,116 executions pass
  unchanged CPU thresholds and readback guards.
- 151 standard native controls pass: 120 BCn, 18 Wrapper copies, 13 general.
- 145 broader cases: 82 PASS, 53 EXECUTED, five QUERY_ONLY and five SKIP.
  All 52 executed raster scene readbacks match v0.4.3.
- 40 independent CPU-reference material pairs pass. RGB/host-copy and four
  PVRTC fixture groups pass. Requested alias flags match in 25 render pairs;
  actual alias activation is not independently instrumented.
- Focused BC1 testing: 116 exact Samsung pairs, 14 real RE2 BC1 mip payloads
  identical directly and through the Wrapper, and 32 same-command-buffer
  streaming cases / 256 draws across v0.4.3 and v0.4.4.
- Fresh host decoder/platform checks pass. Unchanged encoder and Android
  queue-policy evidence is retained with its source identities. The tested
  library is the output of a fresh serial build; no second rebuild is claimed.
- GPU counters remain unchanged. Thermal pauses use battery temperature 42 C.

[Evidence](../data/devices/SM-S926B/2026-10-16-memory-throughput/README.md)
· [Memory and performance report](../docs/investigations/memory-throughput-20261016.md)
· [BC1/material review](../docs/investigations/bc1-material-review-20261016.md)

## Performance and open limits

The fresh five-trial cohort measures 18.2%/37.4% less BC4/BC5 GPU upload time
than v0.4.3. Results vary across cases. Two small OIT cases have higher medians;
a duplicate-binary control also shows substantial timing variation. These
negative observations remain published. Stable-clock parity and game FPS
improvements are not established.

The connected SM-S926B has 12 GB RAM. RE2 DX12 opening/crashing on 8 GB phones
has not been reproduced or certified fixed. The provided reports do not
establish a CMA cause, Wrapper staging leak or kill reason. Exact BCn textures
still retain their original and decoded planes, which can consume substantial
RAM. Full CTS, physical display scanout and RT execution remain unvalidated.

The sampled ATOS resources from clothing, hair and plants are BC1 UNORM with
material data in RGB. Their isolated readbacks pass, including the installed
Wrapper path. The actual defective game draw, resource bindings, material
shader and streaming behavior remain open. Texture/material defects are not
classified as fixed.

Earlier CPU probes passed x64/FEX and x86 WOW64 through FEX and Box64. The
isolated Wine laboratory did not obtain DX11/DX12 passes and was stopped.
Proton ARM64/x86-64 and real DXVK/vkd3d-proton game-path validation remain open.
See the [runtime report](../docs/investigations/own-bcn-runtime-20261015.md).

[Roadmap](../ROADMAP.md) · [Versions and legacy](VERSIONS.md)
