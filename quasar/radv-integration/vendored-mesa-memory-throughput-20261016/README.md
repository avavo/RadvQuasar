# Memory pressure and upload throughput profile

This profile pins the vendored Mesa 26.3.0-devel base `3c51dc0c` and the
Quasar memory/throughput successor to v0.4.3. The cache ABI is
`quasar-mesa-memory-throughput-abi-v12`.

Exact BC4/BC5 uploads distribute each block across four invocations. BC6H/BC7
retain their preceding block mapping after the experimental mapping failed to
improve BC7. The BC7 mode-6 shortcut and fragment storage-loop wave32 preference
were also rejected after paired measurements showed regressions. The BC6H/BC7
decoder and fragment subgroup policy remain the v0.4.3 implementations.

Allocation protection scales to physical RAM without changing Vulkan heap
sizes. Command-buffer reset honors upload-resource release, and large upload
allocations are discarded on reset on the smaller RAM class or under pressure.
The bounded BO pool supports reclamation and a single allocation retry after
reclaiming cached entries. No active command-BO cache population is assumed.

The exact BCn images still retain source and decoded storage. These changes do
not certify RE2 on an 8 GB phone, eliminate Android memory pressure, or prove
the CMA/fence hypothesis in the supplied reports. Historical provenance and
required third-party notices are preserved.

Use the [build instructions](../../BUILDING.md) with this directory's source
manifest. Validation must identify the exact library hash.
