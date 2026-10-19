# Quasar 0.4.6 MM Memory

Delivered 18 October 2026, Android arm64 / Xclipse 940 (SM-S926B). Built on 0.4.5 R4 RE4 Auto.
`Quasar-v0.4.6-MM-Memory.zip` was copied to Download on the PC and phone and installed directly as
`files/contents/adrenotools/Quasar-v0.4.6-MM-Memory` for the Miles Morales shortcut.

- BC storage aliasing now activates. It could never activate before: the plane-1 format was read
  before assignment and the alias flags were computed before `emulate_bc`.
- BC5 UNORM keeps the ASTC carrier in `QUASAR_BCN_COMPRESSED=2`; EAC RG11 only with
  `QUASAR_BC5_ASTC=0`. BC5 3D images use a new 3D ASTC carrier by default
  (`QUASAR_BC5_ASTC_3D=0` restores RG8).
- Other defaults are unchanged: BC4→BC3, BC6H→RGBA16F, BC7→RGBA8.

Opt-in memory options (all off by default):

| Variable | Effect |
|---|---|
| `QUASAR_BCN_COMPRESSED=2` | BC7 → BC3 carrier (lossy) |
| `RADV_XCLIPSE_BC7_ALIAS=1` | with mode 2, BC3 shares the BC7 storage: 1 instead of 2 bytes per texel |
| `QUASAR_BC6H_RGB9E5=1` | BC6H UFLOAT → RGB9E5 (lossy) |
| `RADV_XCLIPSE_MEMORY_RESERVE_MB` | memory budget reserve, up to 2048 |

Known limit: with the alias, copying raw BC7 blocks out of an aliased image returns BC3 blocks.

## Identities and validation

Library SHA-256 `2596e9b99737bcd0fd62ab1e7de3d1f914288cc781be56e7fee0ba69c83bcdcf`, ZIP SHA-256
`e7d16df1214d1999bc244d32fba956cb8987991a37a149c6d705ccdfd919cbe5`. Source profile
[vendored-mesa-spiderman-alias-20261018](../../../quasar/radv-integration/vendored-mesa-spiderman-alias-20261018/source.json),
[validation](validation.json), [investigation](../../../docs/investigations/spiderman-mm-memory-20261018.md).

96 BCn controls on the phone: 92 pass, 2 known-limit, 2 unsupported harness scenes, GPU fault
counters unchanged. Game FPS and memory with this exact library were not measured (the phone was
locked when the run started). No Wine, FEX, Wrapper, vkd3d or thermal control changes.
