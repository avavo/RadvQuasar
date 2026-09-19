# 2026-09-19 — address arithmetic on the SM-S926B

The blocker named in the previous report. Scope was held to exactly that: the
only ALU opcode emitted is `v_add_nc_u32`, the one this backend already has
hardware evidence for. No shift or multiply opcode was invented, and no
resource beyond the two already proven bindings was introduced.

`address_gpu=PASS`, 23/23, `fault_count=0`, guards clean throughout.
Log: `run.log`.

## What was actually new

| Piece | Status before | Status now |
| --- | --- | --- |
| `v_add_nc_u32` with the VGPR form of `src0` (`0x100+n`) | inference | **proven** |
| `v_add_nc_u32` writing a VGPR other than v0 (`vdst` ≠ 0) | inference | **proven** |
| MUBUF address from a register (dword1 bit 22) on a **store** | inference | **proven** |
| ...on a load, from v1 rather than v0 | inference | **proven** |
| v1 being allocated at all under the captured `RSRC1` | assumption | **proven** |

Doubling is the only multiply available without a shift opcode, so a scale of
4 is two `v_add_nc_u32`. The client carries a tripwire that refuses to submit
any image containing a word outside the evidenced set; it never fired.

## Stage 1 — VGPR operand form, constant store address

Store target is still a constant offset, so addressing is not yet in play.
Predictions were exact, using the highest-lane-wins behaviour established by
`2026-09-19-dispatch-01`:

| scale | local_size_x | expected | readback |
| --- | --- | --- | --- |
| ×2 | 1 / 2 / 4 / 64 | 0 / 2 / 6 / 126 | 0 / 2 / 6 / 126 |
| ×4 | 1 / 2 / 4 / 64 | 0 / 4 / 12 / 252 | 0 / 4 / 12 / 252 |

`changed=[0,1]` in every case. Eight exact hits across two scales and four
sizes is not a coincidence of a stuck value.

## Stage 2 — every lane writes its own slot

`B[id] = id`, address from the scaled register. The guard window was widened
to the lane count and **every slot was read back individually**.

| lanes | changed words | wrong slots |
| --- | --- | --- |
| 1, 2, 4, 8, 32, 64 | 1, 2, 4, 8, 32, 64 | 0 in all cases |

**This closes the inference left open by `dispatch-01`.** That run could only
observe the value of the lane that won a race to one shared address, so
"`v0` is the local invocation index *for each lane*" was explicitly recorded
as inference rather than result. Here lane *i* wrote value *i* into slot *i*,
for every lane, up to 64. It is now measured, not inferred.

Negative control at 4 lanes with the register-addressed store and no
dispatch: nothing moved anywhere.

## Stage 3 — `B[id] = A[id] + 1`

Both accesses register-addressed, across the two proven bindings. Each lane
was seeded a **distinct** input (`seed + i*0x1111`) so a wrong index cannot
pass by accident.

| lanes | changed `[A,B]` | wrong slots | A untouched |
| --- | --- | --- | --- |
| 1, 2, 4, 8, 32, 64 | `[0,n]` for each n | 0 | yes |

`changed_words[A] == 0` in every case: the load side never writes.

## Regressions

`regression_add1` — the constant-offset `A[0]+1 -> B[16]` program — re-ran in
the same session after all of the above and still gives
`readback=13579be0 changed=1`.

Host suites, unchanged counts except the new coverage:
`xir_prog_unit=PASS 26/16`, `isa_unit=PASS 32/13`,
`xirp_multi_unit=PASS 23/55` (`build-isa-xir-host-20260919-10`). The three
predicted images are pinned word for word in `test_xirp_multi.c` and match
what the device executed.

## Fail-closed

Two separate opt-ins, `scale_address` and `vaddr_addressing`, each required on
its own. Checked on the device (`address_fail_closed=PASS violations=0
checks=4`) and in 17 new host negatives: each opt-in missing, no profile at
all, scale outside {2,4} (0, 1, 3, 8 all refused), an address register used
without being produced, a scale reading the address register, a
register-addressed access also carrying an immediate offset, a
register-addressed load and store on one resource (they alias by
construction), scaling a compile-time literal, and NULL destinations.

## Register window

The encoder does not pretend to have a general allocator. The window is
stated in `sgpu_xir_prog.h` and enforced:

```
VALUE_MAIN / VALUE_ALU -> v0   the scalar being computed; the ADD is in
                               place, exactly as the captured kernel does it
VALUE_ADDR             -> v1   a byte address that must survive the load
```

A program needing a third simultaneously live value is refused. The
instruction walk is a linear grammar — `source [SCALE] [LOAD] [ADD] STORE
END` — tracking which value id currently occupies v0, not a table of special
cases.

## Still not proven

Subtraction and every other ALU opcode; scales other than 2 and 4; a third
live value; combining a register address with an immediate offset; Y/Z thread
dimensions; workgroup id (`TGID_*_EN` are still 0 in `RSRC2`); bounds
behaviour when a computed address runs past `num_records`.

## Reproduce

```
quasar\scripts\build-xirp-device.ps1 -OutputDirectory <fresh> `
    -Client tools/sgpu-address-client.c -Name sgpu-address-client
adb -s RQCWC05E23D push <fresh>\sgpu-address-client /data/local/tmp/xirp01/adr
adb -s RQCWC05E23D shell chmod 755 /data/local/tmp/xirp01/adr
adb -s RQCWC05E23D shell /data/local/tmp/xirp01/adr 0x13579bdf
```
