# `vendor/` — proprietary blobs (NOT for public push)

Contents are **git-ignored by design** (see root `.gitignore`):

- `vulkan.samsung.so` (42 MB) — Samsung proprietary Vulkan ICD from the device.
- `libdrm_sgpu.so` — Samsung SGPU libdrm from the device.
- `vulkan.radv_eden.so` — local HAL adapter build.
- `SM-S926B-opensource/` — Samsung open-source kernel snapshot reference.

Do not commit these to GitHub. For sharing, use private distribution or
GitHub Releases with a clear proprietary license notice, and record SHA-256
hashes (see `data/devices/*/hashes.txt` and
`radv-xclipse940/docs/LOCAL_FINDINGS.md`) instead of the binaries.
