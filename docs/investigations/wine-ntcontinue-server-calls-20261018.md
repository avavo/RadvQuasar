# RE4: wineserver traffic from NtContinue on ARM64EC (2026-10-18)

Status: the self-context binary fast path was built and installed for an experimental device test on 2026-10-18. The suspend-poll optimization remains unbuilt and untested. A stable FPS improvement has not been demonstrated.

## What the "anti-tamper loop" actually is

Saved profiles: `artifacts/re4-startup-20261018/attempt31/perf-relaunch2.data` (tid 14802) and
`perf-black31.data` (tid 12221). Symbolized against the phone's own `ntdll.so` (identical to
`%TEMP%/quasar-external-refs/quasar4-wine-inputs-20261012/ntdll.so`, sha256 `0ce40b5d…a6e6`,
which has full DWARF). simpleperf reports callchain addresses as return address − 2.

In both profiles, every server call on that thread comes from inside Wine, not from the game:

| Site (phone source line) | Call | Server request |
| --- | --- | --- |
| `signal_set_full_context` :374 | `NtQueryInformationThread(GetCurrentThread(), ThreadSuspendCount)` | `get_thread_info` (14) |
| `signal_set_full_context` :392 → `NtGetContextThread` :479 | `NtQueryInformationThread(GetCurrentThread(), ThreadBasicInformation)`, only used to check "is this handle me?" | `get_thread_info` (14) |

`signal_set_full_context` is `NtContinue`. So each exception that returns to x64 code costs two
server round trips. The measured ~50k requests/s means about 25k exceptions/s on that thread.
The samples in `segv_handler`/`virtual_handle_fault`/`setup_raise_exception` suggest the
exceptions are access violations; the FEX SMC/JIT guard-page handling in
`ResetToConsistentStateImpl` is the likely source (not confirmed).

## Which Wine the phone runs

`files/contents/Wine/10-arm64ec-0` ("Proton 10 arm64ec for newer cmod versions") was built from
`wine-arm64ec-10`. That is Proton 10 (306 server requests: esync/fsync, `flush_key_done`, …)
plus an **older revision of bylaws/wine `arm64ec-10`** ("WIP: ntdll: ARM64EC suspend support").
`wine10-quasar4-20261012-src` is upstream 10.0 (protocol 855, 292 requests). Upstream 10.0 has
neither server call, and an ntdll.so built from it cannot talk to the phone's wineserver.
**The same applies to the sibling FUSE-case build.** No public copy of the exact fork was found
(checked GameNative/proton-wine, bylaws, Pipetto-crypto, coffincolors).

## Fixes (both semantically safe)

1. **NtGetContextThread:** `handle == GetCurrentThread()` ⇒ `self = TRUE` without a server call.
   Real handles still get the query, which this fork needs so it doesn't `NtSuspendThread` itself.
   Patch: `quasar/wine-integration/ntdll-arm64ec-thread-fastpath/0001-…patch` (against bylaws
   `arm64ec-10` head; still needed there).
2. **ThreadSuspendCount poll:** on the phone, `usr1_handler` rings the ARM64EC `SuspendDoorbell`
   (`ChpeV2CpuAreaInfo+0x20`) when the thread is `InSimulation`. FEX traps at the next block
   (`brk #0xCAFE`), clears the doorbell and returns through `NtContinue`. Wineserver always stops
   a running thread with SIGUSR1 (`stop_thread`), so a suspend is pending only if the doorbell was
   rung. Setting a per-thread flag in that branch and polling only when it is set is equivalent.
   bylaws `arm64ec-10` head already does exactly this (`arm64_thread_data()->suspend_pending`), so
   no source patch is needed beyond rebasing onto it.

Expected effect: 2 → 0 server calls per exception for this thread (~50k/s fewer requests; frees
most of wineserver's ~40% core and the thread's kernel time). Not measured.

## Remaining work: drop-in for the phone (byte patch, designed, not written)

The only ABI-safe artifact is a patch of the phone's own `ntdll.so`. The flag lives at
`teb+0x300` (= `arm64_thread_data+0x10`, matching bylaws head). DWARF says `arm64_thread_data` is
0x10 bytes inside the 0x80-byte `cpu_data`, so that slot is unused there. None of the patch
sites is a branch target. Put the code islands in a new R+X PT_LOAD made from PT_NOTE (vaddr
0xD0000, page-aligned file offset at EOF):

- A `0x5c6d4` (`mov x2, sp`) → `b A`: `cmn x20,#2; b.eq 0x5c708; mov x2,sp; b 0x5c6d8`.
  The self path only uses x19/w21/x22 (it never reads `[x29+0x1c]` or x23).
- B `0x5c3fc` (`mov w22, w0`) → `b B`: `mov w22,w0; bl 0x72424 <NtCurrentTeb>;
  ldr w8,[x0,#0x300]; cbz w8,skip; str wzr,[x0,#0x300]; b 0x5c400; skip: b 0x5c44c`.
- C `0x5d758` (`b 0x5d7b8`, doorbell branch; x0 = TEB, w9 = 1) → `b C`:
  `str w9,[x0,#0x300]; b 0x5d7b8`.

Before writing the bytes, check each original instruction word. Afterwards, disassemble the
result and, with the user's OK, dlopen it in `/data/local/tmp` before any Winlator A/B test.
Reverting means restoring the original file.

## Self-context candidate implemented later on 2026-10-18

`quasar/scripts/patch-wine-ntdll-thread-fastpath.py` produces a separate candidate
from the exact phone binary, guarded by its complete SHA-256. Only the self-query
site at `0x5c6d4` is redirected. The four-instruction island tests the pseudo-handle
and either enters the existing self path or executes the displaced instruction
and resumes the original real-handle path. The suspend-count poll is unchanged.

The complete program-header table is relocated into a new RX segment; PT_NOTE,
the Android identification note, existing symbols and relocations are retained.
This differs from the earlier proposal to replace PT_NOTE. Candidate SHA-256:
`8a49f07b92d2d45524bcb2cabd3ca0bb0a280caf69b31486bd8aef5af34ce389`.

`quasar/tests/wine-ntdll-self-context-emulation.py` executed both actual AArch64
function bodies in Unicorn: 36 combinations of context flags and pseudo/real
handles produced identical context output, return value, stack restoration and
callee-saved registers. Wine/server call targets are mocked in this test. The
pseudo-handle query count fell from one to zero; real-handle call sequences were
unchanged. Reapplying the binary patch is refused by its hash guard.

`quasar/tools/wine-ntdll-loader-probe.c` compiled with NDK r29, API 28,
`-Wall -Wextra -Werror`. Both original and candidate passed dlopen/dlsym/dlclose
on the phone before installation. Evidence is under
`artifacts/re4-startup-20261018/wine-self-context/`.

Installed by `quasar/scripts/install-re4-wine-self-context.py`, which waits for
Windows processes to exit and preserves a verified original. Remote backup:
`/data/user/0/com.winlator.vanilla/files/quasar-backups/re4-wine-self-context-20261018`.
The first preflight refused installation while processes were still exiting;
the retry completed after adding a bounded exit wait. No alternate Wine build
or wineserver was installed.

Attempt 37 mapped the new code segment and reached a rendered in-game treasure
map notification. The later system exit record reports LOW_MEMORY for the
Winlator application at 16:59:03. This is not a successful stability or FPS A/B.
The sampled wineserver syscall rate also came from a different game phase and
must not be compared causally with the earlier ~50k requests/s estimate.

The candidate is experimental: real concurrent suspension and asynchronous
unwinding through the new island were not validated by the emulation test.
The second optimization must not be described as installed or measured.
