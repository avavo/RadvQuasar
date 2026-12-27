# Changelog

## Quasar 0.5.2

- Added a Linux glibc ARM64 ICD build with X11, Wayland and headless WSI.
- Enabled ThinLTO in Android ARM64 and Linux glibc release builds. Release builds reuse the existing Xclipse 940 PGO profile. The profile was trained on an earlier source revision and was not retrained for 0.5.2.
- Added per-model Xclipse binning and conservative ZPP policies for 530, 540 and 920. The new binner path is opt-in. The existing Quasar 940 path and its higher ZPP cap are preserved.
- Added opt-in per-draw VRS for Xclipse 530, 540, 920 and 940. It is restricted to single-sample, depth-tested draws with shaders classified as safe.
- Added a bounded exact-loop NIR unroll policy for Xclipse 530. The existing 940 compute unroll path is preserved.
- Avoided repeated GFX10.3 index-type writes after auto-index draws when the instance-packing state has not changed.
- Kept Quasar's existing BCn, memory aliasing, task/mesh, cooperative-matrix and compatibility paths. Xclipse 940 task-shader exposure remains opt-in.
- Added host tests for VRS, model-specific ZPP/binning and draw-state policies, plus a NIR loop-unroll unit test in CI.
- No support was added for Xclipse 550, 950 or 960.

See [release notes](docs/releases/0.5.2.md) and the [feature and validation matrix](docs/releases/0.5.2-validation.md).
