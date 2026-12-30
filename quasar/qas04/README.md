# QAS-04 — Adaptive Memory Optimization

QAS-04 adds an evidence-driven policy layer over QAS-03 samples, QAS-01 thermal
snapshots, and an explicitly bounded transient resource-pool utility.

The policy never treats device-wide AMDGPU bytes-moved deltas as DRAM bandwidth
or cache metrics. It does not modify RADV resource management by itself.
Applying a proposal requires explicit opt-in and a caller-supplied adapter;
unknown/hot thermal state blocks execution.

`TransientResourcePool` is a host-side utility for callers that can safely
provide opaque resources and a disposer. It demonstrates bounded reuse and
eviction behavior, but is not wired to RADV BO allocation in this release.

No GPU benchmark, Mesa build, Android NDK build, or Exynos hardware validation
is claimed. QAS-04 integration with QAS-02 is API-level/advisory only; the
existing QAS-02 cache and scheduler remain unchanged and are not connected to
native RADV compiler hooks.
