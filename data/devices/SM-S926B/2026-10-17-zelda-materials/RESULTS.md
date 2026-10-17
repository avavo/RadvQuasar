# Zelda material diagnostics before the Soula merge — 2026-10-17

These are historical results on SM-S926B / Xclipse 940, not validation of the
merged driver. Full logs, screenshots, device configurations and shader dumps
remain local. The aggregate counts are in [test-summary.json](test-summary.json).

- Material export: stock 2304/2304; v0.4.4 and candidate with VM disabled each
  failed 1440/2304; both candidates with VM enabled passed 2304/2304.
- ASTC: stock, partial native with Mesa emulation, and full native each passed
  672/672 regions covering all 28 LDR formats. No isolated-test GPU fault
  counter increment was observed.
- Zelda with the pure VM candidate still had corrupt water and five new GPU
  timeouts/resets. DCC disabled did not correct the water. The full native ASTC
  candidate also did not correct it; counters remained 5/5 during that window.
- The textureGather probe was compiled for Android and Windows only; no GPU
  run was performed before the investigation was paused.

The stock/Jim comparison in the game is the user's report. No new Zelda test of
the Soula frontface correction was performed as part of the merge.

Pure VM library SHA-256:
`1e8bb22a5819a8bd3c3bc7b3b8cbb4f63fc4aaa207fa408867b50248a01e29e0`.
Full native ASTC library SHA-256:
`fa874ac3af2c89e396035d13814218e564c9434ffb26d5052ecf396e51d4d0a4`.

The native ASTC mode 2 remains opt-in. Mode 1 is the default.
