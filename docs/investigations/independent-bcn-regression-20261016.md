# Independent BCn controller and v0.3.1 regression comparison

The final candidate fixes two integration regressions found in v0.4.1: RGB
uploads selected a packed one-component copy format or the graphics path,
losing channels; buffer uploads of PVRTC skipped their dedicated decode route.
RGB copies now preserve component width and use compute unpacking. PVRTC buffer
uploads now reach the dedicated decoder before the generic copy path.

The active BCn controller and BC3/EAC encoders are local Quasar implementations.
The legacy controller, shader, EAC fitting LUT, and timing header are removed.
The source manifest pins their absence and the new compile inputs. Arrays,
volumes, copy regions, pitches, state restoration, and deferred visibility are
preserved. Cache ABI v10 separates the changed meta pipeline interfaces.
Mesa/Intel format-table notices and the port's compatibility provenance remain.

## Regression evidence

The [device record](../../data/devices/SM-S926B/2026-10-15-independent-bcn/README.md)
identifies the tested library and all public derivatives. The baseline comes
from the actual phone Download ZIP, not a reconstructed build. Its library hash
matches the archived v0.3.1 identity, although its ZIP metadata differs.

The final seeded runner covers eight emulated formats, legal BPTC modes,
1x1 through 1023x511 images, odd dimensions, padded/offset buffers, mips,
arrays, volumes, swizzles, image/block copies, and legacy/core/KHR copy APIs.
All 558 cases on each driver pass the independent CPU oracle with unchanged
thresholds and intact readback guards. Additional native, loader, material,
RGB, PVRTC, lifecycle, and raster controls pass within their recorded scopes.
The five unsupported raster scenes remain skips. RT pipeline creation/query is
not a ray-tracing execution test. Alias-flag equality does not independently
prove aliased-surface activation.

The earlier v0.3.1/v0.4.1 matrix retains native sRGB, anisotropy, and view-alias
oracle differences seen on both drivers. These are not relabelled as passes.
The older 1440-pixel swapchain failure is absent in the successor. Missing legacy
video/PVRTC fixtures are classified as unavailable; four separate PVRTC fixture
groups execute instead. The isolated Wine test method was not resumed.

## Compressed quality limits

Compressed storage is optional and lossy. The exact path remains the default.
The strict original CPU thresholds were preserved for these measurements:

| Format / carrier | v0.4.1 maximum component error | New maximum error |
| --- | ---: | ---: |
| BC4 UNORM / BC3 alpha | 2 | 2 |
| BC5 UNORM / EAC RG11 | 9 | 11 |
| BC4 SNORM / EAC R11 | 8 | 14 |
| BC5 SNORM / EAC RG11 | 8 | 14 |
| BC7 UNORM / BC3 | 163 | 215 |
| BC7 sRGB / BC3 sRGB | 226 | 248 |

The new BC7 encoders reduce the number of failing pixels in these synthetic
images but produce larger outliers. They are not promoted as a fidelity
improvement. The portable encoder host test verifies bit packing and constant
controls; it does not turn a lossy encoder into exact BCn support.

## Performance

Fresh three-pair upload medians against the actual v0.3.1 library were:

| Format | v0.3.1 ms/upload | Candidate ms/upload | Median time reduction |
| --- | ---: | ---: | ---: |
| BC4 | 0.122490 | 0.108207 | 11.7% |
| BC5 | 0.232478 | 0.218000 | 6.2% |
| BC7 | 1.157903 | 0.345336 | 70.2% |

Clock scaling is automatic and the raw samples vary substantially. The earlier
v0.4.1 session showed different BC4/BC5 medians without a corresponding change
to their exact decoding algorithm, illustrating why these percentages cannot
be treated as general FPS gains. BC7 is consistently favorable in these three
pairs. Earlier same-clock N-body evidence is retained separately in the
v0.3.1/v0.4.1 records. No game performance conclusion follows from this suite.

## Source and repository review

The final context comparison retains 373 matching lines against the reference
delta, including 33 lines from upstream Android sync-header materialization,
ABI/hardware definitions, and executable Xclipse compatibility. This is not an
exclusive-authorship count or clean-room certificate. Replacing the BCn modules
does not justify claiming the entire port has no inherited contributions.
Required notices and historical evidence remain; the obsolete gitlink is gone.

At the recorded GitHub language snapshot, Quasar contains 37,528,472 C++ bytes
(20.1251%) versus 8,852,743 (24.0834%) in the reference repository. Quasar has
about 4.24 times as many C++ bytes; its larger C/other source tree lowers the
percentage. These statistics describe tracked source, not compiled code or
performance. The snapshot predates this reorganization; no Linguist overrides
were added to change the percentages.

The root README is introductory, root Markdown entrypoints are English, current
status/milestones/versions live under `status/`, and prior checkpoints are
archived. The active source is vendored Mesa; dated patch profiles are legacy
reproduction inputs. Unrelated local files are preserved.
