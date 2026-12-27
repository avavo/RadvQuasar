# Quasar source module

The active Quasar 0.5.1 profile is based on Mesa
`83f308a58e9c16c5730690944be77f639149bb1d`.
The [source manifest](radv-integration/vendored-mesa-v051/source.json)
pins the build inputs. Android ARM64 builds use ThinLTO and the reused
Xclipse 940 PGO profile by default.

- [Build guide](BUILDING.md)
- [Xclipse 530 and 920 review](docs/xclipse-920-530-review.md)
- [Optimization notes](../docs/architecture/optimizations-051.md)
- [Current status](../docs/status/STATUS.md)
- [Tests](tests/README.md) and [build scripts](scripts/README.md)

Historical profiles require their matching source revisions. Device testing
and Vulkan CTS for 0.5.1 remain pending.
