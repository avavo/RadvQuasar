# Xclipse 530 and 920 review

The 920 report identified Quasar 0.5.0 and DXVK 1.9.2-sarek. The log ended at
frame 1040 after 38.822 seconds. Its last memory entry reported 3343 MiB
allocated and 3283 MiB used. A black screen and process termination were
reported. The log contains no exception stack or Vulkan device-loss result
that establishes the cause. A crash tombstone or logcat capture would help
identify it.

## Changes

- The 920 reports a dynamic system memory budget through `VK_EXT_memory_budget`.
  `QUASAR_920_DYNAMIC_BUDGET=0` restores the previous estimate. This does not
  change an application's own VRAM limit or impose a new allocation cap.
- The 920 records memory summaries by default. `QUASAR_920_MEMORY_STATS=0`
  disables them; `RADV_XCLIPSE_MEM_LOG=1` enables detailed logging.
- The 530 and 920 accept a linear Android image fallback only for recognized
  Samsung RGB handles with matching dimensions, stride and allocation.
  Unknown layouts are rejected. Native-buffer creation propagates layout
  failures for these models.
- Reusing an existing buffer object no longer counts it again against the
  limit for new kernel allocations.
- The 530 avoids `CLEAR_STATE` when context restoration is active.
  `RADV_XCLIPSE_CTXINIT=0` permits the previous clear-state path.
- Shared Vulkan extension paths are advertised on supported Xclipse models.
  `RADV_XCLIPSE_DISABLE_EXTENSIONS=portable` hides the shared group for
  comparisons. Individual extension names can also be specified.

Host tests and cross-compilation cover source behavior. The reported crash,
black screen and rendering on physical 530/920 devices remain unverified.
