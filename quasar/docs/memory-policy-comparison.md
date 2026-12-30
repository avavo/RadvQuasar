# Memory policy comparison

## Scope

The source comparison uses the recorded 0.4.9T revision
`9c79d3b8719cecaabb09664d35318bc66ff7cda6` and the current working tree.
The separately supplied 0.4.9T ZIP has a different ICD hash. Its exact source
revision is unknown, so source findings cannot be attributed to that binary.
See [the artifact investigation](../../docs/investigations/legacy-t-comparison-20261228.md).

## BO admission and reporting

Both source revisions use a large-BO guard based on total RAM minus a reserve,
capped at 8 GiB. The reserve is 1 GiB for totals up to 9 GiB and 512 MiB above
that. Requests below 2 MiB bypass this guard. When the SGPU counter is readable,
the guard also checks the 8 GiB global GTT ceiling. These are admission checks,
and they do not guarantee that Android will keep the process alive. Concurrent
allocations can pass the check before their counters are updated. The guard
does not directly reject allocations based on `MemAvailable`.

The current tree allows eligible parked BOs to be reused before admission
and trims parked BOs before a rejection. The 940 memory-limit switch controls
both the guard and dynamic reporting there. Other GFX11 paths keep the guard.
The reported heap cap is independent of admission. `QUASAR_RAM=1` reports
a 2 GiB local heap on 940 unless overridden. The 530 also has a conservative
2 GiB reported-heap preset when total RAM is at most 9 GiB.

Dynamic `VK_EXT_memory_budget` reporting uses available system RAM minus the
reserve, distributes that headroom across heaps, and includes existing usage
up to the heap limits. It is enabled by default on 530, 920 and 940 under their
respective switches. It is advisory and can differ from the hard guard.
`RADV_XCLIPSE_MEMORY_RESERVE_MB` changes the reported reserve only. Android
snapshots are cached for up to 250 ms and can be unavailable.

## Synthetic budget comparison

The following uses one hypothetical 8 GiB heap, 2 GiB existing usage and the
listed available RAM. It is a policy calculation, not measured device RAM.

| Total RAM | Available | BO guard | Dynamic budget | Budget with 2 GiB heap |
| --- | --- | --- | --- | --- |
| 6 GiB | 3 GiB | 5 GiB | 4 GiB | 2 GiB |
| 8 GiB | 4 GiB | 7 GiB | 5 GiB | 2 GiB |
| 12 GiB | 6 GiB | 8 GiB | 7.5 GiB | 2 GiB |

Prefer dynamic reporting with the guard retained. It reacts to other processes
and avoids permanently understating a 12 GiB device. A 2 GiB reported heap is
an opt-in fallback for games that oversubscribe their streaming pools or ignore
the budget. It can also cause unnecessary streaming. Compare game crashes,
peak system memory, frame times and texture quality before choosing a preset.
Neither policy guarantees a lower peak for every game.

## Buffers and lifetime

The recorded 0.4.9T source released the 940 CPU-upload buffer above 1 MiB on
reset under low-memory conditions. The current 940 path releases both upload
and VRAM linear suballocation BOs above 256 KiB on reset, and above 64 KiB
under pressure. Other GPUs retain these buffers on reset unless resource
release is requested. Both approaches grow linear buffers geometrically.
More aggressive release reduces retained capacity but can increase allocation
and mapping work on the next recording.

The current submit path retains bounded CPU-side handle and hash-index arrays
per queue. At the 65,536-handle limit, the index has 131,072 entries. These
arrays are host allocations and do not count as texture BOs. The BO pool's
policy allows 8 MiB on systems up to 9 GiB, 64 MiB above that, and zero under
pressure. Actual reuse requires the cacheable BO flag and matching keys.

For a single 4096×4096 mip, ignoring alignment, the BC6H split plus raw blocks
uses 112 MiB versus 144 MiB for RGBA16F plus raw blocks. The earlier 940
allocation sweep measured those same sizes for that case. BC5 and BC7 each
have a 16 MiB raw plane and a 16 MiB ASTC 4×4 plane when both are retained.
Eligible aliasing can avoid the second allocation only when the layout and
usage checks permit it. BC7 BC3 has the same nominal carrier size as ASTC
4×4, and may share a matching raw layout. Their visual errors differ.

## Measured on Xclipse 940

The [device report](../tests/results/bcn-budgets-r17-xclipse940.json) records
the exact driver and probe hashes. The SM-S926B reported about 10.94 GiB total
RAM and 3.90 GiB available before the run. The default local heap was 8 GiB
with a 3.40 GiB reported budget. The 2 GiB heap preset reported a 1.60 GiB
budget. Available memory can change between queries. These values are
observations from one run, not fixed limits or a game stability measurement.

For 4096×4096 single-mip images, Vulkan reported 32 MiB for BC5 and BC7
with the defaults, 32 MiB for BC7 with the BC3 option, and 112 MiB for BC6H.
The decoded controls reported 48 MiB for BC5 and 80 MiB for BC7. These are
image memory requirements, including alignment. The probe did not bind image
memory, submit GPU work or measure peak process memory.

To repeat the query, compile `quasar/tools/vk-bcn-allocation-probe.c` for
Android ARM64 with the Mesa `include` and `src` include directories, then run
`quasar/scripts/compare-memory-budgets.py` with `--serial`, `--driver`,
`--probe` and `--output`. The script checks transferred file hashes and removes
its own temporary device directory.

Run the synthetic policy checks with a C compiler using
`quasar/tests/memory-policy-compare.c` and `quasar/include` as an include
directory. The tests do not run GPU workloads or establish game stability.
