# `evidence/` — raw device captures

- `device-captures/` — loose root-level dumps consolidated here during the
  2026-09-07 cleanup (`sgpu_*`, `drm_*`, `memory_vm`, `vulkan_*`, `vkjson`,
  `modules`, `render`, `dt_resources`, …). Raw, unedited, per-file provenance
  in headers where present.
- `README-CONSOLIDATED.md` / `RadvLogs/` — earlier consolidation snapshot
  (historical, kept as-is).

Validated, per-device results live in `/data/devices/` (SM-S721B, SM-S926B).
Do not treat a capture filename as proof of GPU execution — check
[port status](../docs/status/PORT_STATUS.md) and `data/devices/SM-S926B/2026-09-06-bringup/RESULTS.md`.
