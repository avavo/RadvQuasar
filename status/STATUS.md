# Current status

Updated 2026-10-16. [Quasar v0.4.3](../packages/quasar940-adrenotools/quasar4-platform-20261016/README.md)
is packaged and delivered to the phone's Download directory with the ZIP hash
verified. Delivery did not change the launcher's driver selection.

The driver uses vendored Mesa 26.3.0-devel base `3c51dc0c`, cache ABI v11.
Quasar implements the exact BC4/BC5/BC6H/BC7 kernels, their pipeline/upload
controller, and optional BC3/EAC encoders. The legacy BCn controller, shader,
fitting LUT, and timing header are removed. RGB copy routing/format selection
and buffer-to-PVRTC uploads repair regressions found in v0.4.1. BC1–BC3 remain
native; exact decoded storage remains the default.

The reviewed BCn integration, queue/register setup, GPU/memory policy,
descriptor LOD packing and Android layout/fence coordination now use local
Quasar routines. Command-buffer tracking is initialized once, and invalid
address32 allocations are rejected with cleanup. This reimplementation does
not establish zero historical reference contributions or exclusive ownership
of the whole port.

## Validation

- 558 candidate seeded BCn cases paired with the published v0.4.2 library:
  1,116 executions, all passing unchanged CPU thresholds and guards.
- 151 standard native controls: 120 BCn, 18 through the Wrapper, 13 general.
- 145 broader cases: 82 PASS, 53 EXECUTED, five QUERY_ONLY, five SKIP.
  All 52 executed raster scene readbacks match the baseline.
- 40 CPU-reference material pairs pass. RGB/host-copy and all four PVRTC
  fixture groups pass. Requested alias flags on/off match in 25 render pairs;
  actual alias activation was not independently instrumented.
- Fresh host platform checks and the 96-configuration Android policy unit pass.
  Earlier decoder/encoder host evidence is retained for unchanged inputs.
  The tested library comes directly from the fresh build; no second independent
  rebuild is claimed. GPU fault counters stay unchanged. The battery pause
  threshold is 42 C.

[Complete evidence](../data/devices/SM-S926B/2026-10-16-port-contract/README.md)
· [Technical report](../docs/investigations/port-contract-regression-20261016.md)

## Open limits

The optional compressed encoders are lossy and remain off. Their measured
quality limits are unchanged from v0.4.2. Textual matching retains 190 context
lines in 42 files, including upstream material, documentation, ABI/hardware
bindings and common integration. That count is not exclusive authorship and
does not establish a zero-reference or clean-room driver.

The validated target is the SM-S926B / Xclipse 940 with 12 GB RAM. Full CTS,
game stability, physical presentation, RT execution, and an 8 GB device are
not certified. BC5/BC7 upload medians are close to v0.4.2 in the new sample;
automatic clock changes prevent general FPS claims.

CPU probes previously passed x64/FEX and x86 WOW64 through FEX and Box64.
The isolated Wine laboratory did not obtain DX11/DX12 passes and was stopped.
Proton ARM64/x86-64, real DXVK/vkd3d-proton game paths, and observed game
texture/shadow defects remain open. See the [runtime report](../docs/investigations/own-bcn-runtime-20261015.md).

[Roadmap](../ROADMAP.md) · [Versions and legacy](VERSIONS.md)
