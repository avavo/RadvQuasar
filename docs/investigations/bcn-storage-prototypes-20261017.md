# ASTC and BC6H storage prototypes

Date: 2026-10-17. Device: SM-S926B, Xclipse 940.

The strongest precision-preserving candidate in this experiment is BC6H RGB
split into RG16F and R16F while retaining the original compressed data. Its 4K
allocation requirements total 112 MiB instead of 144 MiB. RGBA16F-only totals
128 MiB, but requires a resource lifecycle in which the compressed original can
be released. RGB9E5 totals 80 MiB with the original retained, with additional
quantization and loss of negative values. The tested legacy ASTC encoder reduced
storage but had substantial conversion cost and content-dependent image errors.

These are standalone GPU prototypes, not selectable modes integrated into the
Quasar driver. They do not establish full Vulkan resource compatibility or game
performance. The delivered 0.4.5 library and ZIP were preserved.

## Evidence

- [Full records](../../artifacts/bcn-storage-prototypes-20261017/run02/results.json)
- [Derived results and Arm checks](../../artifacts/bcn-storage-prototypes-20261017/run02/summary.json)
- [Build manifest](../../quasar/build-bcn-storage-prototype-20261017/probe/build-manifest.json)
- [Arm tool provenance](../../quasar/build-bcn-storage-prototype-20261017/arm-oracle/provenance.json)
- [GPU harness](../../quasar/tools/vk-bcn-storage-prototype.c)
- [Compute shader](../../quasar/shaders/bcn-storage-prototype.comp)
- [Sampling shader](../../quasar/tests/graphics/scenes/bcn-storage-sample.frag)
- [Runner](../../quasar/scripts/run-bcn-storage-prototypes.py)
- [Analysis](../../quasar/scripts/analyze-bcn-storage-prototypes.py)

Driver SHA-256:
`567e1ec60781aa8fb946c73397fe7b0ea6787ca5096c61853bcb9e70d2a94fcb`.

The ASTC packer is the existing MIT-licensed
`mesa/src/compiler/glsl/bc_astc_pack.h`, retaining its Lee Gao attribution. It was
reused for this experiment, not introduced as a new encoder or enabled in the
driver. Arm astcenc 5.7.0 was obtained from the official release; the archive was
verified against its official SHA-256 before using the independent decoder.

## Method and scope

Fourteen cases cover BC5 UNORM, BC7 UNORM and sRGB, and signed/unsigned BC6H with
each requested storage layout. There are 34 quality runs and 42 performance runs,
plus one retained failed checker attempt. Tests include 128×128 textures,
257×129 textures with padded edge blocks, structured data and legal-mode random
blocks. BC7 random data covers all eight modes and BC6H covers all fourteen legal
modes. Both nearest and linear sampling are exercised. Performance uses 512×512
textures, three trials per case, and reversed case order in the second trial.

Each prototype reads BCn blocks from an SSBO, converts into output buffers,
copies the result into native sampled images and renders to RGBA32F. The split
layout samples two images and reconstructs RGB with alpha 1. Conversion timing
includes buffer-to-image copies; pipeline creation is recorded separately. Warm
conversion batches eight operations, and sampling batches sixteen full draws.
Disk shader caching is disabled. DVFS is not controlled. These kernels and their
staging path differ from the installed driver's optimized decode path; their
absolute timings must not be substituted for shipping-driver timings.

The source-retaining cases keep the compressed SSBO. RGBA16F-only frees it after
conversion completes and before steady sampling. This tests the storage
lifecycle, not whether every Vulkan image is permitted to discard its original
compressed representation. Readback, copying, aliasing, external memory and
updates still require an integration design and separate validation.

## Allocation and temporary storage

MiB below are queried Vulkan allocation requirements for 4096×4096, one mip,
using native sampled images and buffers. They are not resident process-RAM
measurements. The original BC5/BC6H/BC7 data is 16 MiB at this size.

| Layout | Retained allocation MiB | Conversion resource peak MiB |
| --- | ---: | ---: |
| BC5 original + RG8 | 48 | 80 |
| BC5 original + ASTC 4×4 | 32 | 48 |
| BC7 original + RGBA8 | 80 | 144 |
| BC7 original + ASTC 4×4 | 32 | 48 |
| BC6H original + RGBA16F | 144 | 272 |
| BC6H RGBA16F only | 128 | 272 |
| BC6H original + RGB9E5 | 80 | 144 |
| BC6H original + RG16F + R16F | 112 | 208 |

The peak column includes the original input, output staging buffers and sampled
images in this prototype. It excludes the harness's CPU oracle, readback/render
targets, pipeline and context allocations. It is not a measurement of the
shipping driver's peak. Direct image writes or compatible storage views could
remove prototype staging allocations in a later implementation. RGBA16F-only
reduces retained storage but did not reduce this prototype's conversion peak.

## BC6H precision

All sixteen comparisons of RGBA16F-only and split RGB against original-retaining
RGBA16F were byte-identical: both signs, both quality-test sizes and both filters.
Nearest sampling also matched the independent CPU BC6H decoder exactly. Linear
sampling has FP16 texture-filter rounding differences from a full-FP32 CPU
bilinear model, but the candidates introduced no additional difference from the
GPU RGBA16F baseline in these comparisons.

RGB9E5 nearest output matched Mesa's independent CPU RGB9E5 packing/unpacking
reference exactly for the finite quality fixtures. Its differences from BC6H
therefore represent the smaller format's quantization, not a detected packing
error in the prototype. In the unsigned 128×128 random fixture, 17,032 positive
RGB components became zero and the maximum absolute HDR-value error was 96.
These are raw HDR values, not an 8-bit color-error scale. A shared exponent can
remove dim components when another component is much brighter. In the signed
fixture, 24,799 negative components became nonnegative. RGB9E5 is therefore not a
general replacement for signed BC6H.

The first 512×512 signed RGBA16F attempt stopped because the checker rejected two
negative infinities. Negative infinity is a permitted signed-BC6H case, as
described by [Microsoft's BC6H format documentation](https://learn.microsoft.com/en-us/windows/win32/direct3d11/bc6h-format).
The checker was corrected to classify expected special values separately from
unexpected nonfinite output. The GPU shader hashes remained identical across
that correction. The original attempt, updated build manifest and successful
rerun are retained. Finite-value error statistics exclude special values and
special-value mismatches are reported separately; the input was not discarded.

## ASTC precision

The experiment tests ASTC 4×4. It does not implement BCn conversion to 6×6 or 8×8.
All nine GPU-generated quality streams were independently decoded by Arm.
Nearest GPU sampling differed from Arm's decoded output by less than one unit
on a 255 scale. This supports correct decoding of these streams; it does not
make transcoding lossless.

| Source and fixture, 128×128 | Maximum source difference on a 255 scale | Alpha threshold crossings |
| --- | ---: | ---: |
| BC5 random | 36.04 | 0 |
| BC5 structured | 1.00 | 0 |
| BC7 random | 225.69 | 51 |
| BC7 structured | 6.88 | 0 |
| BC7 sRGB random | 246.53 | 51 |
| BC7 sRGB structured | 7.00 | 0 |

For sRGB, the difference is measured after conversion to linear sampling values,
scaled by 255; it is not encoded-sRGB byte error. BC5 metrics evaluate its two
data channels. The larger fixtures include worse outliers. Alpha crossings use
the 0.5 threshold. These synthetic results do not measure visible game quality.

Twelve additional Arm reference encodings compare fastest and medium settings
on the host. Medium improved the structured BC5 fixture to approximately zero
byte error and improved several BC7 quality measures. Random BC7 still had
outliers and alpha crossings. Host reference quality is not a measurement of
Arm encoder performance on the phone. The legacy GPU encoder's quality and
runtime are not inherent fixed costs of ASTC as a format.

## GPU performance

Medians of three runs, in ms, for a 512×512 input. All cases include prototype
staging. A sampled draw covers the complete image.

| Case | Warm conversion | Nearest draw | Linear draw |
| --- | ---: | ---: | ---: |
| BC5 to RG8 | 0.3070 | 0.1520 | 0.1712 |
| BC5 to ASTC | 1.0825 | 0.2039 | 0.1946 |
| BC7 to RGBA8 | 2.0066 | 0.1693 | 0.1730 |
| BC7 to ASTC | 27.2666 | 0.0656 | 0.0749 |
| BC7 sRGB to RGBA8 sRGB | 2.1511 | 0.2748 | 0.2279 |
| BC7 sRGB to ASTC sRGB | 34.7156 | 0.3252 | 0.2341 |
| BC6H unsigned, RGBA16F + original | 0.9497 | 0.2397 | 0.2105 |
| BC6H unsigned, RGBA16F only | 1.1418 | 0.4179 | 0.3917 |
| BC6H unsigned, RGB9E5 + original | 0.8026 | 0.2271 | 0.2150 |
| BC6H unsigned, split RGB + original | 0.8384 | 0.1960 | 0.1998 |
| BC6H signed, RGBA16F + original | 0.9816 | 0.2418 | 0.2368 |
| BC6H signed, RGBA16F only | 1.1360 | 0.2455 | 0.2392 |
| BC6H signed, RGB9E5 + original | 0.8059 | 0.1776 | 0.1871 |
| BC6H signed, split RGB + original | 0.3793 | 0.0768 | 0.0665 |

There is substantial clock-related variation in individual samples. In
particular, the two RGBA16F retention modes execute the same conversion shader;
their timing difference is not evidence that retaining the original changes
decode work. The split layout's small timing comparisons are not a general FPS
claim. The legacy ASTC encoder's much larger conversion cost is clear in this
workload. Median cold pipeline creation was approximately 1.34 seconds for
BC5/ASTC and 6.88–7.54 seconds for BC7/ASTC with caching disabled.

Maximum recorded battery temperature was 41.6 C; the pause threshold remained
45 C on battery temperature only. Maximum recorded GPU temperature was 58 C.
All six GPU fault counters stayed unchanged: GHG_S and GTO_S remained 5, with
the other four at 0. No game or full Vulkan compatibility validation was run.

The next integration candidate is split FP16 RGB with the original retained,
because it saved 22.2% of retained image storage without additional observed
sampling error. RGBA16F-only saves 11.1% when dropping the original is legal.
RGB9E5 requires an explicit precision tradeoff and unsigned-content policy. The
legacy ASTC encoder requires further work before a default-enabled driver path.
