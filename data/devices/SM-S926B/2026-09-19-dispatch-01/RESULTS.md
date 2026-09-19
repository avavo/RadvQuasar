# 2026-09-19 — dispatch geometry and the per-lane launch value, SM-S926B

Objective 5. Deliberately the lowest-inference experiment available: the
shader stores `v0` without ever writing to it, so whatever wave launch leaves
in `v0` is what lands in memory. **No new instruction encoding is introduced.**
The program is the already proven prologue, descriptor loads, `s_waitcnt`,
store and `s_endpgm`, with the buffer load removed.

Only `COMPUTE_NUM_THREAD_X/Y/Z` and the `DISPATCH_DIRECT` dimensions vary.

`dispatch_gpu=PASS`, 11/11, `fault_count=0`. Log: `run.log`.

## Guard against silent IB drift

The multi-resource submit path now builds the IB with the geometry
parameterised. `open()` asserts, before any submit, that this builder
reproduces the previously proven `shader_ib()` **word for word at 1×1×1**, for
both the dispatch and the no-dispatch form: `ib_equivalence=PASS words=256`.
So a geometry result can never be an artefact of a rewritten IB.

## Measurements

Each geometry ran three times. The value is the content of `B[0]` after the
dispatch; the probe word was seeded to a distinct non-answer before every run,
so a stale value cannot masquerade as a result.

| local_size_x | grid_x | invocations | observed (3 runs) |
| --- | --- | --- | --- |
| 1 | 1 | 1 | 0, 0, 0 |
| 2 | 1 | 2 | 1, 1, 1 |
| 4 | 1 | 4 | 3, 3, 3 |
| 64 | 1 | 64 | 63, 63, 63 |
| 1 | 2 | 2 | 0, 0, 0 |
| 1 | 4 | 4 | 0, 0, 0 |
| 4 | 4 | 16 | 3, 3, 3 |

## What this establishes

**Proven on the device:**

1. `COMPUTE_NUM_THREAD_X` takes effect. The stored value tracks
   `local_size_x` exactly across 1, 2, 4 and 64.
2. `v0` is a **per-lane** value, not a constant: at `local_size_x = 64` it
   reaches 63, which no single-lane explanation accounts for.
3. `v0` is **local to the workgroup**. Raising `grid_x` to 2 or 4 with
   `local_size_x = 1` leaves it at 0, so it is not a global index and not the
   workgroup id.
4. The value observed is `local_size_x - 1` in every case, and it is
   **deterministic**: 3/3 identical at four different sizes. When many lanes
   write one address the highest lane's value is what survives.
5. `DISPATCH_DIRECT` dimensions take effect without faults up to 16
   invocations, and the negative control at 4×4 still moves nothing.
6. The proven arithmetic program stays correct under many invocations:
   `A[0]+1 -> B[16]` gives the right answer with `changed_words=1` and clean
   guards at both 1 and 16 invocations.

**Still inference, stated as such:** that `v0` holds *the local invocation
index X for each individual lane*. What was measured is only the value of the
lane that wins the race to a shared address. The reading is strongly supported
— it matches `local_size_x - 1` at four sizes and is workgroup-local — but
proving it per lane needs each lane to write its own address, which requires
address arithmetic the encoder does not have yet. Recorded as the next step,
not as a result.

**Not measured at all:** Y and Z thread dimensions beyond 1, workgroup id
(`COMPUTE_PGM_RSRC2` `TGID_*_EN` are 0, so it is not even supplied), local
size above 64, grids above 4, and the packing of several id components into
one VGPR.

## Fail-closed

The launch-value shape is a new program shape and is gated on its own profile
flag. It is refused with `-ENOTSUP` when that flag is absent even if every
other opt-in is on — checked on the device (`probe_fail_closed=PASS rc=-95`)
and in six host negatives: no opt-in at all, a byte offset on a launch value,
a binding on it, a descriptor set on it, and an ADD folded onto it.

Host suites after the change: `xir_prog_unit=PASS 26/16`,
`isa_unit=PASS 32/13`, `xirp_multi_unit=PASS 15/32`
(`build-isa-xir-host-20260919-08`). The predicted 12-word image for this shape
is pinned in `test_xirp_multi.c` and matches what the device executed.

## Reproduce

```
quasar\scripts\build-isa-xir-host.ps1 -OutputDirectory <fresh>
quasar\scripts\build-xirp-device.ps1  -OutputDirectory <fresh> `
    -Client tools/sgpu-dispatch-client.c -Name sgpu-dispatch-client
adb -s RQCWC05E23D push <fresh>\sgpu-dispatch-client /data/local/tmp/xirp01/disp
adb -s RQCWC05E23D shell chmod 755 /data/local/tmp/xirp01/disp
adb -s RQCWC05E23D shell /data/local/tmp/xirp01/disp 0x13579bdf
```
