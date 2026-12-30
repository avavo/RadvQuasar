# QAS-02 — Shader Compilation Intelligence Engine

QAS-02 adds conservative host-side shader inspection, content-addressed artifact caching, bounded priority scheduling, thermal-aware admission policy using QAS-01 snapshots, and compile metrics.

## Implemented modules
- **02A Analyzer:** SPIR-V instruction-stream/header inspection and heuristic NIR text-dump counting. It does not replace SPIRV-Tools or Mesa's NIR parser.
- **02B Cache:** SHA-256 keyed cache namespace includes driver/compiler identity; atomic writes; payload integrity checks; corrupt-entry eviction.
- **02C Scheduler:** bounded priority queue and concurrency admission. QAS-01 thermal snapshots reduce concurrency at configured temperature thresholds. Missing telemetry is reported as unknown and does not invent a temperature.
- **02D Optimization intelligence:** uses the existing Mesa NIR optimization passes as evidence/catalogue only. No passes are removed, reordered, or transformed by QAS-02. The Mesa passes `nir_opt_dce`, `nir_opt_constant_folding`, `nir_opt_copy_prop`, and `nir_opt_algebraic` remain the authoritative compiler implementations.
- **02E Profiler:** compile-duration, maximum, failures, recompiles, recorded CPU time, and queue latency metrics. An importer consumes the existing RADV/ACO JSONL/CSV telemetry emitted from `mesa/src/amd/vulkan/radv_shader.c`; it reports the measured begin-to-binary-callback interval without mislabeling it as GPU execution time.
- **02F Controller:** composes the modules and reports integration boundaries.

## Usage
From repository root:

```sh
PYTHONPATH=quasar python3 -m qas02.cli inspect shader.spv
PYTHONPATH=quasar python3 -m qas02.cli inspect-nir shader.nir
PYTHONPATH=quasar python3 -m qas02.cli --cache-dir /tmp/qas02-cache report --aco-telemetry quasar/tests/data/aco-telemetry.sample.jsonl
```

## Important integration boundary
The source tree contains Mesa RADV, ACO, SPIR-V-to-NIR, NIR optimizers and `radv_pipeline_cache.c`. QAS-02 currently supplies a standalone intelligence layer and safe policy primitives; the existing RADV/ACO binary-callback telemetry is already emitted by the base tree and can now be ingested by QAS-02. However, QAS-02 does **not** yet hook its own cache or scheduler into RADV pipeline-cache internals or asynchronous driver queues. The cache is a QAS-02 artifact cache, not a replacement for Vulkan's `VkPipelineCache` or RADV's existing BLAKE3-keyed cache. No shader bytecode is modified and no FPS improvement is claimed.

## Thermal policy
Consumes QAS-01 telemetry snapshots supplied by caller. It never writes sysfs, changes clocks/voltage, disables throttling, or changes operating-system thermal limits. It is a compile-admission recommendation, not a hardware thermal controller.
