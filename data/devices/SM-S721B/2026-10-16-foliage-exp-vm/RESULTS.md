# Foliage as opaque cards: discarded pixels wrote depth (SM-S721B, 2026-10-16)

Device: SM-S721B (Xclipse 940, 8 GB). No logcat or private capture is published here; the
numbers below come from the probe output and the sanitized IB words.

## Game symptom

**Far Cry 2** (DXVK 2.3.1 D3D9, Winlator Ludashi 2.8.2, Quasar 4 Paridade):

- Leaf cards are opaque squares at anti-aliasing None. The profile has AlphaToCoverage="0", so
  the game uses the alpha test.
- With MSAA the game switches to alpha-to-coverage, and A2C was already correct.
- The Samsung driver is not a usable control in this game: it shows unrelated corruption.

**Ghost of Tsushima** (vkd3d-proton, video from the 12 GB device): same polygonal canopy
silhouettes.

## Probe: `vk-foliage-probe` (51 cases + 2 Z-prepass cases)

Cases that already PASSED before the fix, on Quasar and on Samsung:

- without a depth buffer: discard, demote, demote+dFdx, demote with a dynamic op, A2C 1x, spec
  constant alpha test (plain and packed);
- an exact mirror of DXVK 2.3.1 `DoFixedFunctionAlphaTest` (precision 0/7/15, spec and dynamic);
- the GPL variants;
- 10 D3D9 format swizzles;
- BC1 punch-through alpha and BC3 alpha against an independent CPU decoder.

Cases that FAILED before the fix use a depth buffer, with the leaf drawn at 0.5 and a red quad at
0.75 drawn after it:

| Depth case, D32/D32S8/D16, 1x and 4x | Samsung | Quasar before | Quasar + fix |
| --- | --- | --- | --- |
| A2C only | PASS | PASS | PASS |
| A2C + discard | PASS | FAIL (holes 512/512) | PASS |
| demote | PASS | FAIL | PASS |
| discard | PASS | FAIL | PASS |
| Z-prepass discard/demote, colour mask 0, then EQUAL pass | PASS | FAIL | PASS |
| hole depth read back (D32 1x) | 0.750 | 0.500 | 0.750 |

- Parity + fix, `RADV_XCLIPSE_EXP_VM=1`: 0 failures. With `=0`: 18 depth failures + 2 Z-prepass
  failures, as before.
- The same failures exist in every older build tested: quasar-best, p71e, p71a, p70n, p69c.

## IB comparison (discard shader, D32 1x)

- The draw state is the same on both drivers: DB_SHADER_CONTROL 0x850, Z test LESS + write.
- Only the shader differs:
  - Samsung ends with `f880180f 03020100` (`exp mrt0 done vm`), and has the null export
    `f8001800` for fully killed waves.
  - Quasar ended with `f880080f` (`exp mrt0 done`, no VM).
- Setting bit 12 through the existing `RADV_XCLIPSE_COLOREXP_BITS=0x1000` knob fixed every case,
  before the proper compiler change.

## Regression and game result (Parity + fix)

- L1 scenes vs Parity: **220/220 readbacks identical**. The same 52 scenes ran; the same 5
  unsupported scenes were skipped.
- Far Cry 2 at AA None: **leaves correct**, and the white jagged horizon is gone.
- That needed the cache-UUID policy string. Without it, the pinned build id made the game reuse
  Parity's cached shaders, and the probe with the cache enabled reproduced it:
  - `expvm`: FAIL;
  - `expvm2` (with the policy string): PASS.

## v0.4.4 + fix (this branch)

- **Build:** `build-vendored-mesa.ps1`; `mesa-source.py` reports source_identity PASS (13012
  files) with the six updated hashes. The stripped library is 17829736 bytes.
- **Probe, shader cache disabled:**
  - `RADV_XCLIPSE_EXP_VM=1` (default): 0 failures;
  - `=0`: 20 failures (18 depth + 2 Z-prepass). That is the unfixed v0.4.4 behaviour.
- **L1 scenes, fix vs `EXP_VM=0`:** 220/220 readbacks identical (52 scenes run, 5 skipped on
  both).

## Not covered

- Ghost of Tsushima has not yet been tested on the fixed build.
- No CTS run.
- Performance impact not measured. It is expected to be nil: one encoding bit, same instruction
  count.
