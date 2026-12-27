# Quasar source module

The active Quasar 0.5.5 profile is based on Mesa
`83f308a58e9c16c5730690944be77f639149bb1d`.
The [source manifest](radv-integration/vendored-mesa-v055/source.json)
pins the build inputs. Android ARM64 and Linux glibc ARM64 builds use ThinLTO
and the Xclipse 940 PGO profile by default. The Linux package includes X11,
Wayland and headless WSI.

- [Build guide](BUILDING.md)
- [Xclipse 530 and 920 review](docs/xclipse-920-530-review.md)
- [Current status](../docs/status/STATUS.md)
- [Tests](tests/README.md) and [build scripts](scripts/README.md)
- [0.5.5 validation](../docs/releases/0.5.5-validation.md)

Historical profiles require their matching source revisions. The new training
record describes synthetic workloads and the device used.
The vendor binner and ZPP paths for 530/540/920 are opt-in. Per-draw VRS is
off by default and can be selected with `RADV_XCLIPSE_VRS=1` (2x1) or `=2`
(2x2). Task shaders use the graphics-stream path on supported Xclipse profiles. See the [release notes](../docs/releases/0.5.3.md)
for model-specific conditions and validation limits.
