# `vendor/` — device blobs and kernel snapshot (tracked)

Contents are committed to this (private) repo as reference material:

- `vulkan.samsung.so` (42 MB) — Samsung proprietary Vulkan ICD from the device.
- `libdrm_sgpu.so` — Samsung SGPU libdrm from the device.
- `vulkan.radv_eden.so` — local HAL adapter build.
- `SM-S926B-opensource/` — Samsung open-source kernel snapshot reference
  (~2.5 GB, ~108k files).

Do **not** make the repo public without removing or re-licensing the
proprietary blobs. SHA-256 hashes are recorded under `data/devices/*/hashes.txt`
and `radv-xclipse940/docs/LOCAL_FINDINGS.md`.
