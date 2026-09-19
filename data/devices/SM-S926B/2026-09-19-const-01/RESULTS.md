# 2026-09-19 — literal materialisation on the SM-S926B

Objective 4, first increment. This closes the standing blocker recorded in
`sgpu_isa.c` as *"no capture shows a literal materialized into a register
without a prior LOAD"*.

`const_gpu=PASS`, 10/10, `fault_count=0`, guards clean. Log: `run.log`.

## Nothing was invented

The word `0x7e0002ff` is `v_mov_b32 v0, literal` (VOP1 op 1, `src0 = 255`
selecting the trailing DWORD). It is **not a new encoding**: the captured
form-B load kernel already executes exactly that word to materialise a byte
offset, and has done so on this device many times.

What had never run is the program *shape* — a literal feeding a store with no
buffer load anywhere in the program. That is what this client put on the GPU.

Emitted image, 14 words then padding and metadata:

```
b080400a  s_version 0x400a
bf840003  s_cbranch_scc0 +3
be804780  s_getpc_b64 s[0:1]
be800002  s_mov_b32 s0, s2
f4080100  s_load_dwordx4 s[4:7], s[0:1], 0x10
f8000010
f4080000  s_load_dwordx4 s[0:3], s[0:1], 0x00
f8000000
7e0002ff  v_mov_b32 v0, <literal>
<value>
bf89fc07  s_waitcnt lgkmcnt(0)
e0684000|off  buffer_store_dword v0, off, s[4:7], 0
80010000
bfb00000  s_endpgm
```

## Results

| Case | Value | Binding | Store offset | Result |
| --- | --- | --- | --- | --- |
| const_zero | `00000000` | 1 | 64 | PASS |
| const_one | `00000001` | 1 | 64 | PASS |
| const_pattern | `12345678` | 1 | 64 | PASS |
| const_allones | `ffffffff` | 1 | 64 | PASS |
| const_off0 | `a5a5a5a5` | 1 | 0 | PASS |
| const_off4 | `5a5a5a5a` | 1 | 4 | PASS |
| const_off4088 | `feedface` | 1 | 4088 | PASS |
| const_binding0 | `c0ffee00` | 0 | 128 | PASS |
| const_control | — | 1 | 64 | PASS, no dispatch, nothing moved |

`changed_words` was `[0,1]` for every binding-1 case and `[1,0]` for the
binding-0 case, so each write landed in the intended BO and only there.

## What this widens

1. **Arbitrary 32-bit literals** now reach memory, including values the
   arithmetic path could never produce: `0`, `0xffffffff`, and anything above
   the inline-constant range.
2. **The MUBUF store offset field is proven across the range**, not just at
   the two points from `two-ssbo-01`. Executed offsets are now
   0, 4, 64, 128 and 4088 — that is the low end, both ends of the previously
   proven pair, and the top of the 12-bit field's useful range.
3. **Either descriptor slot can be the store target.** Binding 0 (slot 0,
   `srsrc=0`) and binding 1 (slot 1, `srsrc=1`) both work in the same session.

For a generic compiler this supplies `const` and `store` as independent,
composable operations — two of the first entries on the objective-4 list —
with `load` and `add` already proven.

## Fail-closed

The shape is gated on its own `const_value` profile flag. It is refused with
`-ENOTSUP` when that flag is absent even with every other opt-in enabled, and
when no profile is given at all: `const_fail_closed=PASS violations=0`.

Host negatives added in `test_xirp_multi.c`: literal without its opt-in,
literal with no profile, literal bound to a resource, literal given a byte
offset, an ADD folded onto a literal (constant-fold in the caller instead),
and a NULL destination.

Host suites: `xir_prog_unit=PASS 26/16`, `isa_unit=PASS 32/13`,
`xirp_multi_unit=PASS 19/38` (`build-isa-xir-host-20260919-09`). The four
predicted literal images are pinned in the host test and match what ran.

## Still not proven

Register-to-register ALU, subtraction, any second temporary, and address
arithmetic. `sgpu_isa_encode_load_imm()` deliberately still returns
`-ENOTSUP`: it has its own callers and its own regression expectations, so the
legacy helper stays closed and the compositional path is the one to use.

## Reproduce

```
quasar\scripts\build-xirp-device.ps1 -OutputDirectory <fresh> `
    -Client tools/sgpu-const-client.c -Name sgpu-const-client
adb -s RQCWC05E23D push <fresh>\sgpu-const-client /data/local/tmp/xirp01/kst
adb -s RQCWC05E23D shell chmod 755 /data/local/tmp/xirp01/kst
adb -s RQCWC05E23D shell /data/local/tmp/xirp01/kst 0x13579bdf
```
