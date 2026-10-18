# BCn storage options on Quasar 0.4.5

Device: SM-S926B / Xclipse 940. Date: 2026-10-17.

The delivered 0.4.5 library was tested without rebuilding or changing its runtime
code. Its SHA-256 is
`567e1ec60781aa8fb946c73397fe7b0ea6787ca5096c61853bcb9e70d2a94fcb`.
The default exact storage path passed all 68 BC4–BC7 image checks in this matrix.
The optional compressed paths did not meet the unchanged CPU-oracle thresholds.
That threshold failure alone is not a Vulkan conformance finding or a game test.

## Evidence and scope

- [Raw run records](../../artifacts/bcn-options-20261017/run01/results.json)
- [Derived summary](../../artifacts/bcn-options-20261017/run01/summary.json)
- [Stock native control](../../artifacts/bcn-options-20261017/native-control/results.json)
- [Matrix runner](../../quasar/scripts/run-bcn-options.py)
- [Allocation probe](../../quasar/tools/vk-bcn-allocation-probe.c)
- [Image and timing probe](../../quasar/tools/vk-bcn-pattern-probe.c)

Five storage configurations cover the default, BC4/BC3 mode, combined compressed
mode, signed/sRGB exact fallbacks, and requested storage-alias flags. There are
214 image cases, 110 allocation-requirement queries, and 42 timing runs. Images
exercise padded input, mipmaps, arrays, volumes, swizzles, image and block copies,
and signed/HDR floating-point output. The matrix is a focused diagnostic suite,
not the full seeded regression suite or CTS. No games were launched.

Performance uses synthetic 512×512 textures, three trials, and alternating cohort
order. Upload GPU time is the batch of 64 uploads divided by 64. Draw GPU time is
one complete 512×512 draw split into 256 scissors; dividing it by 256 would report
time per scissor, not time per full image. Disk shader caching is disabled. Cold
upload command-recording and completion times are recorded separately. GPU clocks
and DVFS are not fixed. These measurements do not predict whole-game FPS or
streaming stalls.

## Requested image allocation

Values below were returned by `vkGetImageMemoryRequirements` for a 4096×4096,
single-mip optimal image with sampled, transfer-source and transfer-destination
usage. They are image allocation requirements, not measurements of resident
process RAM. The probe does not bind image memory or submit GPU work.

| Format | Default MiB | Compressed mode MiB | Optional backing |
| --- | ---: | ---: | --- |
| BC1 | 8 | 8 | Native BC1 |
| BC2 / BC3 | 16 | 16 | Native BC2 / BC3 |
| BC4 UNORM | 24 | 24 | BC3 alpha |
| BC4 SNORM | 24 | 16 | EAC R11 SNORM |
| BC5 UNORM / SNORM | 48 | 32 | EAC RG11 |
| BC6H unsigned / signed | 144 | 144 | RGBA16F |
| BC7 UNORM / sRGB | 80 | 32 | BC3 |

BC4 UNORM to BC3 copies its block into the BC3 alpha representation. It avoids
the expanded per-texel decoder but does not use less space than R8. Both default
R8 sampling and optional BC3 sampling use the texture hardware after upload.

The requested BC5/BC7 alias flags produced no allocation reduction. This does not
validate an active shared-storage implementation. Source inspection finds their
initialization conditional on `pdev->emulate_bc` before that field is assigned
later in physical-device initialization. The measured result is unchanged
allocation; the initialization order is an explanation from source inspection,
not runtime introspection of the private fields.

## Image differences

The default BC4/BC5/BC6H/BC7 paths passed 68 cases. Maximum component differences
in the optional paths, measured in the 8-bit output tests, were:

| Path | Maximum difference | Strict threshold met |
| --- | ---: | --- |
| BC4 UNORM to BC3 alpha | 2 | No |
| BC4 SNORM to EAC R11 | 14 | No |
| BC5 UNORM to EAC RG11 | 11 | No |
| BC5 SNORM to EAC RG11 | 14 | No |
| BC7 UNORM to BC3 | 244 | No |
| BC7 sRGB to BC3 sRGB | 248 | No |

The signed floating-point EAC tests also retain their separate float errors in
the raw records. Their component delta field is not an 8-bit error measurement.
The exact fallback controls passed nine cases by selecting the default decoded
storage for signed BC4/BC5 and sRGB BC7. That recovers precision together with
the larger allocation; it is not exact compressed storage.

Native BC1/BC2/BC3 sRGB tests differ from the CPU oracle. Four separate tight-input
stock controls (BC1 RGBA sRGB, BC1 RGB sRGB, BC2 sRGB, BC3 sRGB) produced
byte-identical output on Samsung and Quasar. Their captured files and hashes are
retained. These four controls establish that the CPU differences in those inputs
are also present on stock; they do not independently compare every native scene.

## Measured timing

All numbers are medians of three trials on the same delivered library, in ms.
Cold completion includes command recording and GPU completion with disk shader
caching disabled. Warm upload is the GPU timestamp measurement per upload after
the initial pipeline creation. Draw timing measures the complete test image.

| Path | Warm upload ms | Cold first upload ms | Draw ms |
| --- | ---: | ---: | ---: |
| BC4 default R8 | 0.083281 | 6.480898 | 0.444258 |
| BC4 to BC3, mode 1 | 0.037173 | 2281.777695 | 0.445859 |
| BC4 to BC3, mode 2 | 0.037112 | 2192.318242 | 0.451289 |
| BC5 default RG8 | 0.134291 | 7.946602 | 0.481875 |
| BC5 to EAC RG11 | 43.004609 | 2635.988593 | 0.179102 |
| BC7 default RGBA8 | 0.371688 | 63.236797 | 0.432383 |
| BC7 to BC3 | 1.666041 | 2470.308789 | 0.445703 |

BC4/BC3 warm upload was approximately 2.24 times faster, without a storage
reduction or a demonstrated draw-speed improvement. Its cold first upload was
much slower than the default in the cache-disabled test. BC5/EAC warm upload was
approximately 320 times slower; the smaller sampled image was faster in this
draw workload, but that does not remove the conversion cost or image differences.
BC7/BC3 warm upload was approximately 4.48 times slower, with severe image
differences and similar draw timing. DVFS and thermal variation limit small
performance comparisons. These ratios apply to this synthetic workload only.

The EAC fitter searches 16 tables and 16 multipliers, with three fitting
iterations and selector searches per distinct input value for each channel.
This is real encoding work, separate from later hardware texture decoding.
The shared BC3 carrier program also contains the BC7 encoder behind a runtime
codec branch, even when the BC4 path only needs to copy its alpha block. A
specialized BC4 program is a possible way to reduce first-use overhead. Pipeline
compilation as the source of that overhead is an inference from the shader and
the cold command-recording timings, not a CPU profile.

## Limits and remaining implementation

BC5/BC7 ASTC transcoding and the proposed smaller BC6H FP16 layouts are not
implemented selectable paths in this library and were not benchmarked. ASTC
decoding support is a different feature from a BCn-to-ASTC encoder. BC7/BC3
quality results do not establish BC7/ASTC quality or speed.

Two ADB interruptions were retained in the resume history; completed cases were
not rerun. The initial thermal policy paused for GPU temperature as well as
battery temperature. During the run, the user requested pausing only at battery
temperature 45 C. The runner was updated and resumed with that policy; GPU
temperature remains recorded. Both policies and resume times are retained.
The maximum recorded battery temperature in the main matrix was 38.2 C and GPU
temperature was 59 C. All six GPU fault counters remained unchanged in completed
runs and after reconnects; GHG_S and GTO_S remained 5 and the other four remained
0. The four stock comparisons also left the counters unchanged. This does not
establish game stability.

The runtime library, the delivered ZIP and application driver settings were not
changed by this investigation. Each test uses process-local option overrides.
