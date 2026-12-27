# Quasar source module

The active Quasar 0.5.3 profile is based on Mesa
`83f308a58e9c16c5730690944be77f639149bb1d`.
The [source manifest](radv-integration/vendored-mesa-v053/source.json)
pins the build inputs. Android ARM64 builds use ThinLTO and the reused
Xclipse 940 PGO profile by default. Linux glibc ARM64 builds use X11, Wayland,
and headless WSI with ThinLTO and the same reused profile.

- [Build guide](BUILDING.md)
- [Xclipse 530 and 920 review](docs/xclipse-920-530-review.md)
- [Optimization notes](../docs/architecture/optimizations-051.md)
- [Current status](../docs/status/STATUS.md)
- [Tests](tests/README.md) and [build scripts](scripts/README.md)

Historical profiles require their matching source revisions. Device testing
and Vulkan CTS for 0.5.3 remain pending. The PGO profile was not trained on the
0.5.3 source.

The vendor binner and ZPP paths for 530/540/920 are opt-in. Per-draw VRS is
off by default and can be selected with `RADV_XCLIPSE_VRS=1` (2x1) or `=2`
(2x2). Xclipse 940 task shaders remain opt-in through
`RADV_XCLIPSE_940_TASK=1`. See the [release notes](../docs/releases/0.5.3.md)
for model-specific conditions and validation limits.
