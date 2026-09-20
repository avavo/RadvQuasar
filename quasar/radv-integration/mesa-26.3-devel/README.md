# Mesa 26.3-devel Xclipse 940 + Quasar port

Base: official Mesa main commit
`e1f3f372c4a661cd0e71a0cdafc4d469d56ecf35`, `VERSION=26.3.0-devel`, dated
2026-09-19. This is an exact development snapshot, not a released Mesa 26.3.0
tag.

Apply `0001-xclipse940-quasar.patch` to that clean commit. The patch SHA-256 is
`4AA4D57590C0E1AF07DAEEE2FBB712017FBE69900D5E9C3F7912506E428A0D4A` and it
touches 88 paths. `git apply --check` and `git diff --check` were run in a
fresh detached worktree.

The combined patch is intentional: JimVulkan's repository is a flattened
Mesa 26.2.1 import rather than a patch series, and applying its semantic delta
to 26.3-devel crosses compiler, winsys, NIR, Android runtime and RADV internal
interfaces. Keeping the exact base and one generated patch makes the result
reproducible without pretending the old commits replay cleanly.

Device validation is recorded under
`data/devices/SM-S926B/2026-09-20-radv263-clean-icd-01/` (classified matrix
`pass=9 unsupported=3 fail=0`, bidirectional cache separation, ACO control,
packed 8x8x1). The normal ACO path remains
the default. `RADV_QUASAR_INSTALL=1` is opt-in and fail-closed.
