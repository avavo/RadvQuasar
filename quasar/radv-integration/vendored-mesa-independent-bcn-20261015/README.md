# Vendored Mesa with the Quasar BCn controller

Base: Mesa `3c51dc0c602d6370e18ac1bfe7e6f6c68416fbbf`, 26.3.0-devel.
Cache ABI: `quasar-mesa-independent-abi-v10`.

The Quasar controller covers exact BC4/BC5/BC6H/BC7 decoding and optional BC3/EAC
compressed carriers. It caches pipelines, supports arrays/3D images, and reads
buffer addresses for uploads into aliased images. Row/slice pitches, state
restoration, and deferred compute/L2/VMEM visibility before consumers remain.

The local BC3 encoder fits RGB565 endpoints and alpha selectors. The local EAC
encoder searches standard tables/multipliers and refines base values, choosing
peak error before squared-error ties. No precomputed fitting LUT or diagnostic
histogram is allocated. Compressed carriers are lossy and disabled by default.

The legacy BCn controller, shader, fitting LUT, and CPU timing header are removed;
[source identity](source.json) records their required absence. RGB compute-copy
format/routing and the buffer-to-PVRTC route fix regressions found against the
actual v0.3.1 phone library.

Mesa/Intel format-table notices and port/compatibility provenance are retained.
EAC modifier values are Khronos format constants. This is not a clean-room or
exclusive driver authorship claim.

[Build](../../BUILDING.md) · [Status](../../../docs/status/STATUS.md).
The matching release evidence must establish clean-build equivalence and
regression results for the exact packaged library hash.
