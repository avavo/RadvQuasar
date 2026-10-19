# Quasar 0.4.6 MM Memory

Android arm64 / Xclipse 940 (SM-S926B), built on 0.4.5 R4 RE4 Auto. Current delivery is **r2**
(19 October 2026): `Quasar-v0.4.6-MM-Memory-r2.zip` in Download on the PC and phone. The first
delivery (`Quasar-v0.4.6-MM-Memory`, library `2596e9b9…`) stays installed on the phone for the
Miles Morales shortcut until r2 is selected.

- BC storage aliasing now activates. It could never activate before: the plane-1 format was read
  before assignment and the alias flags were computed before `emulate_bc`.
- r2: raw carrier blocks copied out of an aliased image and back into one within the same recording
  (no draw, dispatch, clear or render pass in between) are not decoded twice.
- BC5 UNORM keeps the ASTC carrier in `QUASAR_BCN_COMPRESSED=2`; EAC RG11 only with
  `QUASAR_BC5_ASTC=0`. BC5 3D images use a new 3D ASTC carrier by default
  (`QUASAR_BC5_ASTC_3D=0` restores RG8).
- Other defaults are unchanged: BC4→BC3, BC6H→RGBA16F, BC7→RGBA8.

The [BCn configuration guide](../../../docs/bcn-configuration.md) lists defaults,
all selectors and ready-to-use combinations. `QUASAR_BC5_ASTC=1`,
`QUASAR_BCN_COMPRESSED=1`, `QUASAR_BC6H_RGB9E5=0` and
`RADV_XCLIPSE_BC7_ALIAS=0` are already defaults; they need no manual entries.

Opt-in memory options (all off by default):

| Variable | Effect |
|---|---|
| `QUASAR_BCN_COMPRESSED=2` | BC7 → BC3 carrier (lossy) |
| `RADV_XCLIPSE_BC7_ALIAS=1` | with mode 2, BC3 shares the BC7 storage: 1 instead of 2 bytes per texel |
| `QUASAR_BC6H_RGB9E5=1` | BC6H UFLOAT → RGB9E5 (lossy) |
| `RADV_XCLIPSE_MEMORY_RESERVE_MB` | memory budget reserve, up to 2048 |

Known limit: with the alias, a CPU readback of raw BC7 blocks (or a copy through a buffer) returns
BC3 blocks.

To enable RGB9E5 and BC7→BC3 with shared storage:

```ini
QUASAR_BC6H_RGB9E5=1
QUASAR_BCN_COMPRESSED=2
RADV_XCLIPSE_BC7_ALIAS=1
```

The BC7 alias requires mode 2; with mode 1, BC7 stays RGBA8 and the alias has no
effect. BC5 UNORM stays ASTC. Mode 2 also switches signed BC4/BC5 to EAC unless
`RADV_XCLIPSE_BCSNORM_EXACT=1`; `RADV_XCLIPSE_BC7SRGB_RGBA8=1` separately keeps
BC7 sRGB in RGBA8. Restart the game after changing these values.

## Identities and validation

r2 library SHA-256 `14cb16130a4169d8f23d8e1b5a903abe4ce6b512ec83055fd494817ee3f21ed9`, ZIP SHA-256
`3e8ed9d17547a1314a5a871f6040d52e329d88492874714d1354ec569a204d28`. Source profile
[vendored-mesa-spiderman-alias-20261018](../../../quasar/radv-integration/vendored-mesa-spiderman-alias-20261018/source.json),
[validation](validation.json), [investigation](../../../docs/investigations/spiderman-mm-memory-20261018.md).

The existing evaluator reports 96/96 BCn controls passing with unchanged GPU
fault counters. The [19 October review](../../../docs/investigations/mm-memory-r2-review-20261019.md)
confirmed all 96 raw logs contain results (50 exit 0, 46 exit 1 for lossy
comparisons), but found evaluator false-PASS paths and an image-wide carrier
marker that does not distinguish partial regions/mips. These remain open;
the alias is experimental. Game FPS and memory with this exact library were
not measured. No Wine, FEX, Wrapper, vkd3d or thermal control changes.
