# 2026-09-19 — compositional XIR/ISA executed on the SM-S926B

Objective 1: stop accepting "host PASS" for the compositional path. Every byte
submitted here comes from `sgpu_xirp_lower()` + `sgpu_xirp_encode()`, not from
the golden template emitters.

## Device

| Item | Value |
| --- | --- |
| Model | SM-S926B (`RQCWC05E23D`) |
| Build | `S926BXXSHDZH3` |
| Device date (UTC) | 2026-09-19 15:17 |
| `device_id` / `chip_rev` / `family` | `0x73a0` / `0x02600200` / `147` |
| Toolchain | NDK r29, clang 21, `aarch64-linux-android34` |
| Client | `tools/sgpu-xirp-gpu-client.c` |

## Pipeline actually exercised

```
semantic IR -> sgpu_xirp_lower -> compositional XIR -> sgpu_xirp_encode
  -> program bytes -> byte-for-byte golden comparison (host-side, fail-closed)
  -> program/metadata BO -> descriptor -> VA -> BO_LIST -> IB -> CS_SUBMIT
  -> WAIT_CS fence -> CACHESYNC -> CPU readback + guard scan
```

`sgpu_submit_session_open()` independently re-derives the golden program for the
SSBO cases and refuses to open the GPU when the bytes differ, so the encoder
output is checked twice before any submit.

## Result

`xirp_gpu=PASS`, 14/14 cases, `fail=0`, exit 0. Log: `run-fixed.log`.

| Case | Encoded form | GPU |
| --- | --- | --- |
| push_add1 / add2 / add64 | compact `s_add` operand `80008102/80008202/8000c002` | PASS |
| push_add65 / add66 / literal `0x12345678` | literal form `8000ff02` + DWORD | PASS |
| push_wrap (`0xffffffff`+1 -> 0) | compact | PASS |
| push_control (no dispatch) | compact | PASS, memory untouched |
| ssbo0_add1 / ssbo0_add2 | form A, `e0500000`, selector `4a000081/82` | PASS |
| ssbo1_add1 / ssbo2_add1 | form A, `e0500004` / `e0500008` | PASS |
| ssbo0_wrap | form A | PASS |
| ssbo0_control (no dispatch) | form A | PASS, memory untouched |

Every positive case: `changed_words=1`, `bad_guards=0`, `fence_completed=1`,
`fault_count=0`, context state/state2 clean before and after. Both controls:
`changed_words=0`, readback stayed at the `0xcafedead` sentinel.

`xirp_fail_closed=PASS violations=0 checks=8` — the same device binary also
re-proves the negative domain (unproven ADD constant, CONST without load,
store offset != 64, load aliasing the store, unaligned offset, out-of-resource
offset, binding != 0, resource size != 64KiB).

## Defect found by this run

The first device run was **12/14**: `push_wrap` and `push_control` reported
`golden=FAIL diff_words=1` at byte `0x134` (`encoder=0xbf9f0000`,
`golden=0x00000000`) and were correctly refused before the GPU.

Cause: `encode_push()` in `src/sgpu_xirp.c` never cleared the destination,
while the golden `sgpu_program_emit_add()` starts with a full 64 KiB `memset`.
The literal form writes one word more than the compact form, so its last
padding word at `0x134` survived into the next compact-form program whenever
the caller reused a buffer. The GPU client reuses one static buffer across
cases and exposed it; nothing in the pipeline ever produced wrong ISA on a
freshly zeroed buffer, which is why it had stayed invisible.

The host unit test could not have caught it: `compare_prog()` zeroed the
destination first, with a comment justifying that as "so layout differences,
not dirt, decide the result" — the test encoded the bug as an assumption.

Fixes, both in this commit:

* `src/sgpu_xirp.c` — `encode_push()` clears the program image, matching
  `encode_ssbo()` and the golden emitters. Placed after the domain check, so
  the "destination unchanged on error" contract still holds.
* `tests/test_xir_prog.c` — `compare_prog()` now poisons the destination with
  `0xa5` instead of zeroing it, and asserts a trailing canary so an overrun
  past the 64 KiB image also fails.

Reverting only the `memset` makes the new host test fail at
`diff word[77/0x134]: xirp=0xa5a5a5a5 golden=0x00000000` — the same offset the
device reported, so the regression is real and not vacuous.

## Status separation

* **GPU-proven (SM-S926B):** all 14 cases above, end to end through the
  compositional encoder.
* **Host-only:** `xir_prog_unit=PASS 26/16`, `isa_unit=PASS 32/13`
  (`build-isa-xir-host-20260919-05`), unchanged counts after the stricter test.
* **Not proven here:** anything outside the listed domain. Two independent
  bindings, store offsets other than 64, invocation IDs and dispatch sizes
  remain untested; the encoder returns `-ENOTSUP` for all of them.

## Reproduce

```
quasar\scripts\build-isa-xir-host.ps1  -OutputDirectory <fresh>
quasar\scripts\build-xirp-device.ps1   -OutputDirectory <fresh>
adb -s RQCWC05E23D push <fresh>\sgpu-xirp-gpu-client /data/local/tmp/xirp01/c
adb -s RQCWC05E23D shell chmod 755 /data/local/tmp/xirp01/c
adb -s RQCWC05E23D shell /data/local/tmp/xirp01/c 0x13579bdf
```
