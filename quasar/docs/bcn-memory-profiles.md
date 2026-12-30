# BCn and memory profiles

The driver selects a preferred carrier for emulated BC textures when the
required hardware path is available. Original BC blocks are retained for raw
copies except where a separately enabled, eligible alias policy applies.

| Source | Default selection |
| --- | --- |
| BC4 UNORM | BC3 alpha. The image view maps the alpha channel to red. |
| BC5 UNORM | ASTC 4×4 for 2D and 3D images when native sampling is available. Signed BC5 keeps the signed fallback. |
| BC7 UNORM and sRGB | ASTC 4×4 for 2D and 3D images with native ASTC 4×4 support. 1D uses the existing fallback policy. |
| BC6H unsigned | RGB9E5 on Xclipse 940. Other supported GPUs retain their existing split or RGBA16F path. |
| BC6H signed | RG16F + R16F on eligible Xclipse 530/540/920 images. Xclipse 940 uses RGBA16F while RGB9E5 is enabled. |

BC3 alpha can differ slightly from the BC4 reference. BC5 and BC7 to ASTC are lossy
and can produce visible errors. BC7 2D images can retain only the ASTC carrier
when their usage permits discarding raw blocks. Images requiring raw copies,
mutable views, external memory or a transfer queue retain the original blocks.
The BC6H RGB9E5 path loses precision and cannot represent negative values.
Signed BC6H and mutable signedness pairs retain floating-point carriers.
Validate representative textures before distributing a build.

## Overrides

- `QUASAR_BC4_BC3=0` removes the BC4 preference and uses the legacy policy.
- `QUASAR_BC5_ASTC=0` disables the BC5 ASTC preference.
  `QUASAR_BC5_ASTC_3D=0` disables it for volume images only.
- `QUASAR_BC7_BC3=1` selects BC3 for BC7. Both BC3 and ASTC are lossy.
- `QUASAR_XCLIPSE_ASTC4=0` disables native ASTC 4×4 on Xclipse 540 and 920.
  `QUASAR_530_BC7_ASTC=0` disables it on Xclipse 530.
- `QUASAR_BC7_ASTC4=0` removes the ASTC 4×4 preference.
- `QUASAR_BC7_ASTC_ONLY=0` retains the raw BC7 plane. The default allows
  single-plane storage for eligible 2D images on Xclipse 530/540/920/940.
- `QUASAR_BCN_COMPRESSED=0` selects the legacy decoded carriers.
  Values 1 and 2 select the corresponding legacy policies.
- `QUASAR_940_BCN_EXACT=1` selects decoded carriers on Xclipse 940.
- `QUASAR_ASTC_12=1` selects the existing ASTC memory profile where supported.
  Explicit BC7 carrier settings take precedence over the new preference.
- `QUASAR_BC6H_SPLIT=0` disables split BC6H. Set `QUASAR_BC6H_RGB9E5=0`
  as well to use RGBA16F for unsigned BC6H on Xclipse 940.
- `QUASAR_BC6H_TRACE=1` logs the BC6H image layout decision.
- `QUASAR_BC6H_RGB9E5=0` disables the default RGB9E5 path for unsigned BC6H
  on Xclipse 940. Signed BC6H and mixed signedness views retain floating-point
  storage. `QUASAR_940_BCN_EXACT=1` also disables RGB9E5.
- `QUASAR_RAM=1` enables the existing RAM profile and reported heap preset.
- `QUASAR_MEMORY_LIMITS=0` disables the existing Xclipse 940 memory-budget
  estimate and large-BO admission guard.

## BC6H split storage

Eligible optimal-tiled images with at least 4096 texels in the base 2D
footprint keep the original BC6H blocks and decode RGB into RG16F and R16F.
Sampling and gathers reconstruct the view's component mapping. Mutable images
that need both signed and unsigned views retain the dual RGBA16F layout.
External, sparse, aliased, block-texel-compatible and host-transfer images use
the established fallback. The threshold avoids the extra surface alignment cost
observed for small images on Xclipse 940.

The split requires GFX11 image descriptors without FMASK and is disabled when
RGB9E5 is selected for unsigned BC6H. It is enabled for
Xclipse 530, 540, 920 and 940 when those conditions hold. The 530, 540 and 920
paths have host-side policy coverage and still need device validation.
RGB9E5 opt-in disables the split. The split does not reduce channel precision.


## Validation on Xclipse 940

The Android ARM64 build without PGO or ThinLTO was tested on an SM-S926B.
The library SHA-256 was
`c0b0cb5a38fc86b829649705cfcd633e920a6ea98d04ab2cb589e81b5ea0e2a1`.

Thirty synthetic readback cases covered tight uploads, mipmaps, volumes,
component swizzles, image copies and block copies. BC4 UNORM differed by at
most two 8-bit levels, exceeding the probe's one-level tolerance. BC7 cases
exceeded that tolerance, with maximum differences of 226 for UNORM and 251
for sRGB across the tested paths. Volume cases used the legacy fallback.
Both BC6H signedness cases passed the existing RGBA16F readback checks.

No readback guard violations or changes in the observed GPU fault counters
occurred. These checks do not cover games, CTS, other Xclipse GPUs or the
release PGO binary.

## BC6H split validation

On an SM-S926B with Xclipse 940, the Android ARM64 build without PGO or
ThinLTO was compared against its RGBA16F fallback. The 38 primary signed and
unsigned readbacks matched exactly, including filtering, mipmaps, volume images,
swizzles, gathers, border colors and copies. The mixed BC6H/ordinary-texture
nonuniform descriptor test also matched. These are synthetic GPU readbacks,
not CTS or game validation.

The allocation sweep measured 144 MiB for RGBA16F and 112 MiB for the split
on a 4096×4096 single-mip image, including the retained BC6H blocks. This is a
22.2% reduction in the reported allocation. The tested 3D allocations were
equal, and small images used the fallback. Allocation requirements do not
measure total application RAM or prove game stability.

Build the probes with `quasar/scripts/build-bcn-pattern-probe.ps1`. Run
`quasar/scripts/compare-bc6h-split.py` with `--adb`, `--serial`,
`--driver`, `--probe-dir`, `--output` and `--nonuniform` to
reproduce the paired readbacks. Optional `--cases aniso array padded unaligned
multiregion min max` adds further coverage. Unsupported format features are
reported as skips. The script checks GPU fault counters and limits probe RSS.
