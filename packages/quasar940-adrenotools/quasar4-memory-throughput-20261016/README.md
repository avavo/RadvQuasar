# Quasar v0.4.4 — memory and upload throughput

Android arm64 custom driver for Samsung Xclipse 940, built from vendored Mesa
26.3.0-devel base `3c51dc0c`. Pipeline-cache ABI:
`quasar-mesa-memory-throughput-abi-v12`.

Library SHA-256:
`e687d97cc03607523d3764da84ff54c2ed9117c851a608f774d3ff285c85fbe8`.

BC4/BC5 decoding distributes each block across four invocations. Memory
protection scales to physical RAM, command-buffer reset releases upload
storage when requested, and the BO pool supports bounded reclamation.
BC6H/BC7 and the fragment subgroup policy retain their v0.4.3 implementations
after unsuccessful performance experiments were rejected. Exact BCn storage
remains the default. Required notices and port provenance are preserved.

The driver ZIP and source/evidence ZIP are local build artifacts. The
[validation record](../../../data/devices/SM-S926B/2026-10-16-memory-throughput/README.md)
and [technical report](../../../docs/investigations/memory-throughput-20261016.md)
identify the tested library, results and limitations.

Installing or copying a ZIP does not establish that a launcher selected it.
Delivery preserves the existing launcher selection. RE2 on an 8 GB phone,
existing game material defects, full CTS, physical scanout and RT execution
are not certified by this package.

Validation passes 1,116 seeded executions, 151 standard controls, 40 material
pairs and 52 raster readbacks against v0.4.3 in the broader 145-case suite.
The additional [BC1 review](../../../docs/investigations/bc1-material-review-20261016.md)
passes 116 Samsung pairs, all 14 real BC1 mip payloads directly and through the
Wrapper, and 32 synthetic streaming cases across two Quasar versions.

The final five-trial cohort measures 18.2%/37.4% lower BC4/BC5 GPU upload time
than v0.4.3. OIT results include higher medians and substantial repeatability
variation; this package is not declared universally faster. Required notices
remain included in the ZIP. Import `Quasar-v0.4.4-memory-throughput.zip` through
a compatible loader; copying the package alone does not select it.

`Quasar-v0.4.4-memory-throughput.zip` is in the phone's Download directory,
with SHA-256 verified on the device:
`86fe75b10da89dd18fda215109e508d9fdd48222fe66b53e34fb7b64412be966`.
The existing launcher driver selection was preserved. See the
[delivery receipt](../../../data/devices/SM-S926B/2026-10-16-memory-throughput/public/delivery.json).
