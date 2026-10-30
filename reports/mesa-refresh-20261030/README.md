# Mesa refresh validation — 30 October 2026

Source: [Mesa 27 manifest](../../quasar/radv-integration/vendored-mesa-refresh-20261030/source.json).
The [integration report](../../docs/investigations/mesa-refresh-20261030.md)
describes the changes and scope. Public records omit private device history,
local binaries and host paths.

| Evidence | Result and scope |
| --- | --- |
| [Import inventory](public/import.json) | Exact upstream revisions/archive hashes and canonical old-base checks; identifies two local NIR files omitted from the old changed-file list. |
| [Build](public/build.json) | Android API 34 / AArch64, NDK r29, RE9 Debug; successful link after migrating internal APIs. Fresh configuration with incremental correction builds; no second clean rebuild. |
| [Migration host controls](public/migration-host.json) | 1,024 prior/current color-format pairs and 128 upload-reset cases; actual extracted adapters, asserted callbacks. |
| [Port contracts](public/contract-host.json) | 1,049,040 PM4, 3,932,160 NGG and 400 DCC-MSAA cases using the existing r9 harness. |
| [Cache/options host controls](public/cache-host.json) | Concurrent readers, framing, ordering, tail/environment changes and 768 records. |
| [Native image/default controls](public/device.json) | 33 processes: new Mesa 27 RE9 Debug versus delivered Mesa 26.3 Perf. Fourteen image pairs identical; intact guards; Arm fixture max error 1/255. |
| [Native extension batch](public/batch250.log) | 682,298 checks, 13 GPU submissions; shader info statistics/binary/truncation/disassembly, subgroup partition, MSAA fragment masks, cache reload, image and submit controls. |

The `debug`/`perf` labels in native case names identify the candidate Debug and
the earlier delivered Perf baseline, respectively. This matrix measures
correctness, not Debug/Perf performance on the new base. Both libraries and
the source profile are identified by SHA-256. CPU-reference FAIL statuses for
lossy BCn remain in the record and are not exact-quality passes.

Native protocol uses `vk-bcn-pattern-probe LIBRARY ASSET_DIRECTORY FORMAT VARIANT core`
with `MESA_SHADER_CACHE_DISABLE=true`, `RADV_XCLIPSE_ADPF=0`,
`BCN_DUMP_REFERENCE=1`, `BCN_REPORT_ALLOCATION=1` and a distinct `TMPDIR` per run.
Formats/variants and probe hashes are in the device record. The 17×9 Arm case
uses deterministic BC7 blocks via `BCN_INPUT_BLOCKS`/`BCN_ASSET_SIZE`.
`vk-batch250-probe LIBRARY ASSET_DIRECTORY all` exercises the additional APIs;
its source and executable hashes are recorded. These are repository probes,
not CTS. The new library is loaded only in isolated native probe processes.

Host reproduction from the repository root:

```powershell
python quasar/scripts/mesa-source.py
python quasar/scripts/test-mesa-refresh.py --baseline-ref bc9a827cf --zig C:/tools/zig/zig.exe --output C:/work/migration-controls
python quasar/scripts/test-port-contract-r9.py --baseline-ref 84ae6b1 --zig C:/tools/zig/zig.exe --mesa-build C:/work/quasar-re9-debug --output C:/work/port-controls
python quasar/scripts/test-quasar-cache-policy.py C:/work/cache-controls --zig C:/tools/zig/zig.exe
```

Six GPU fault counters remain zero after the image matrix and extension batch.
Device temperatures/battery readings are recorded; no temperature or battery
cutoff and no Android/kernel thermal change is used. Game/FPS, full CTS and
the optional Quasar compiler remain outside this refresh validation. The Perf
variant is configured in source but was not rebuilt on this new base here.
Earlier ZIPs in Download remain unchanged.
