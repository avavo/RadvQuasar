# Roadmap

The active release and validation limits are documented in
[current status](docs/status/STATUS.md) and the
[0.5.7 validation matrix](docs/releases/0.5.7-validation.md).

## Current priorities

- Extend numerical coverage for cooperative matrices, FP16, FP64 and atomics.
- Test AHardwareBuffer YUV imports, partial texture uploads and memory pressure
  on hardware.
- Run Vulkan CTS, translation-layer and game tests, including long sessions.
- Measure compiler and rendering changes against the reference on each
  supported GPU before enabling new hardware-specific policies.
- Reduce command-recording CPU time, especially Draw, against the measured
  reference baseline. Repeat the comparison with queue-idle and frames-in-flight
  modes and investigate the large run-to-run variation.
- Run downstream installation and rendering checks where a Linux Xclipse
  system is available. The v0.5.6 glibc package passed CI build and packaging
  checks, but has not been tested on Linux hardware.

## Earlier priorities

1. Continue reviewing the retained Xclipse bindings and recorded provenance
   against upstream and hardware evidence. The reviewed integration routines now
   use Quasar modules; hardware/ABI requirements, shared context and required
   notices remain. Textual similarity counts are not authorship certificates.
2. Improve optional compressed-encoder quality and prove actual aliased-surface
   activation separately. Xclipse 940 defaults BC7 to a compact carrier while
   exact decoded storage remains available as an opt-in.
3. Investigate native sRGB, anisotropy, and view-alias oracle discrepancies
   preserved in the comparative test records.
4. Resolve the remaining OIT performance observations with stable-clock and
   real-game measurements. Include shader compilation, memory use, barriers
   and texture streaming; native upload gains do not establish game FPS.
5. Validate DX11/DXVK and DX12/vkd3d-proton through the normal launcher, covering
   Box64, FEX, and relevant Proton architectures. Do not repeat the unsuccessful
   isolated Wine-prefix approach.
6. Capture the resource bindings and material shader of defective RE2 draws.
   The ATOS BC1 assets, 116 native sampling pairs and same-command-buffer
   controls pass; the game's wet clothing, vegetation and shadow defects remain
   open. Investigate HDR and other reported texture defects separately.
7. Reproduce the RE2 DX12 failure on an 8 GB phone with a synchronized memory
   trace and actual exit reason. Extend testing to complete CTS and physical scanout.
   Image-reader surface tests do not measure physical display timing.

[Versions](docs/status/VERSIONS.md) · [Port milestones](docs/status/PORT_STATUS.md)
