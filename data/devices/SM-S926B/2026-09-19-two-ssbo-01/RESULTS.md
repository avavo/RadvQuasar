# 2026-09-19 — two independent SSBOs executed on the SM-S926B

Objective 2 and 3. This is the gate the port was waiting on: the backend now
distinguishes shader identity, resource identity, binding identity, BO handle,
VA, descriptor and BO_LIST entry from one another, and the hardware agrees.

## What actually ran

Four separate GEM objects (A, B, C, D), each 64 KiB, each with its own handle,
its own VA and its own BO_LIST entry. A descriptor-table BO holds one 16-byte
buffer descriptor per slot, slot *i* at table byte *i*·16. The shader reads
binding 0 and writes binding 1; it never names a BO or a VA.

```
XIR (set,binding,byte_offset) -> resource table -> descriptor slot
  -> SGPR quad -> MUBUF srsrc -> distinct BO -> distinct VA -> BO_LIST
  -> IB -> CS -> fence -> CACHESYNC -> per-resource guard scan + readback
```

`two_ssbo_gpu=PASS`, 15/15 checks, `fail=0`, exit 0, `fault_count=0`
throughout, ten CS submissions in one session. Log: `run.log`.

| # | Case | Result | Evidence it is not a disguised single buffer |
| --- | --- | --- | --- |
| — | invalid binding (4 host checks) | PASS | unbound binding, foreign set, missing opt-in all refused before the GPU |
| 1 | `B[16] = A[0] + 1` | PASS | `changed=[0,1,0,0]` — only B moved; A read back unchanged |
| 2 | different values in A and B | PASS | `B[32]` held `0b0b0b0b` across the dispatch |
| 3 | control, no dispatch | PASS | `changed=[0,0,0,0]` in every resource |
| 4 | `A[0] -> B[0]` pure copy | PASS | no ALU instruction emitted at all |
| 5 | `A[0] + 1 -> B[0]` | PASS | store at byte 0 |
| 6 | `A[0] + 2 -> B[16]` | PASS | — |
| 7 | `A[4] + 1 -> B[16]` | PASS | load offset independent of store offset |
| 8 | uint32 wrap across two resources | PASS | `0xffffffff + 1 -> 0` |
| 9 | rebind load A→C, keep B | PASS | same shader bytes, `changed=[0,1,0,0]` |
| 10 | rebind store B→D, keep C | PASS | `changed=[0,0,0,1]`; B kept its previous value |
| 11 | rebind both back to A and B | PASS | D kept its previous value |

Guards are scanned across **every** resource on every step, so a write landing
in the wrong BO fails loudly rather than going unnoticed.

## The decode that made this cheap

`isa/xclipse-940-decode.md` (new) decodes the captured words instead of
treating them as opaque. Three independent words identify the captures as
**GFX11 / RDNA3**, not GFX10: `bfb00000` = `s_endpgm` (GFX11 SOPP op 0x30),
`bf89fc07` = `s_waitcnt lgkmcnt(0)` with the GFX11 counter layout, and
`be804780` = `s_getpc_b64 s[0:1]` (GFX11 SOP1 op 0x47).

`s_getpc_b64` also explains a constraint that was previously only an empirical
rule in `sgpu_submit.c`: the shader takes the **high half of the descriptor
table address from the program counter**, which is why every allowed
`program_va` and `descriptor_va` shares the high word `0x1`. That constraint is
now enforced explicitly, with the reason recorded.

With the decode in hand the two-binding shader needed exactly two new things:

| Mechanism | Before this run | After this run |
| --- | --- | --- |
| `s_load_dwordx4 s[4:7], s[0:1], 0x10` (second descriptor) | inference — SMEM offset had never been varied | **proven** |
| `buffer_store_dword ... s[4:7]` (`srsrc=1`) | already GPU-proven, as a side effect of the PUSH shape | proven |
| `buffer_store_dword ... offset:N` | inference — "BLOCKER #1", store had only ever targeted byte 64 | **proven at byte 0 and byte 64** |
| load → store with no ALU | inference | **proven** |

## Generalisation, not a second path

`sgpu_xirp_encode` no longer copies a template array. It resolves
`(set, binding)` to a descriptor slot and emits the image field by field:
prologue, descriptor loads (slots > 0 first, because slot 0 overwrites the
table pointer), `s_waitcnt`, load, `s_waitcnt`, optional ADD, store, `endpgm`,
padding, metadata. There is no A/B special case.

The single-resource configuration still produces **byte-identical** programs:

* Host: `xir_prog_unit=PASS 26/16`, `isa_unit=PASS 32/13`,
  `xirp_multi_unit=PASS 14/26`, all with golden equivalence
  (`build-isa-xir-host-20260919-07`).
* Device: the objective-1 client was rebuilt on the generalised encoder and
  re-run — `xirp_gpu=PASS 14/14`, every program digest identical to the
  pre-generalisation run (`regression-obj1.log`). No hardware regression.

Limits are stated as a profile (`struct sgpu_xirp_profile`) rather than
scattered through the encoder, and everything outside it fails closed:
26 negative cases in `test_xirp_multi.c` plus 4 on the device cover unbound
bindings, foreign descriptor sets, duplicate table entries, oversized tables,
resource sizes outside the profile, unaligned and out-of-range offsets,
unproven ADD constants, load/store aliasing, the literal load form with two
resources, store offsets past the 12-bit MUBUF field, and malformed shapes.

## Status separation

* **GPU-proven (SM-S926B):** everything in the table above, plus the
  objective-1 regression.
* **Host-only:** the three unit suites; the predicted-word check for
  two-resource images at load offsets/store offsets the device has not run
  individually (e.g. store at 4088).
* **Still inference:** MUBUF store offsets other than 0 and 64; descriptor
  slots beyond 1; the literal load form combined with two resources (refused);
  everything in objectives 4–6.
* **920 reference only:** nothing from the 920 backend was copied. The GFX11
  finding means 920 instruction words would be wrong here.

## Reproduce

```
quasar\scripts\build-isa-xir-host.ps1 -OutputDirectory <fresh>
quasar\scripts\build-xirp-device.ps1  -OutputDirectory <fresh> `
    -Client tools/sgpu-two-ssbo-client.c -Name sgpu-two-ssbo-client
adb -s RQCWC05E23D push <fresh>\sgpu-two-ssbo-client /data/local/tmp/xirp01/two
adb -s RQCWC05E23D shell chmod 755 /data/local/tmp/xirp01/two
adb -s RQCWC05E23D shell /data/local/tmp/xirp01/two 0x13579bdf
```
