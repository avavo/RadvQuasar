# Quasar 0.4.9T and current candidate comparison

## Artifact identity

The history records the 0.4.9T implementation at
`6c31e3a7f0189412c4e07a0cb290a081e8787349` and the packaged ZIP at
`9c79d3b8719cecaabb09664d35318bc66ff7cda6`. The intervening packaging
commit `545ab238` has the same Mesa and Quasar implementation files.
The archived build record identifies Mesa base
`327149eb7eb47c6dcf67e9a618ee5597312f4f11`, ThinLTO enabled and PGO off.

The user-supplied ZIP labeled 0.4.9T has SHA-256
`68507263217550814db61c5e1dfd5de96174c65de5fddaff979d625bb8293366`.
Its ICD has SHA-256
`60ea21fcb5bf11236190e7fcb63324ce21bbc7700bc1e9b5543c169d0764ece7`.
The recorded 9c79d3b87 ZIP has SHA-256
`74db31b0921d17ae1d77d6f2792a7338fe9d1ee26bf79d5a2d4759b7367d46a1`
and its ICD has SHA-256
`555e639d771e5464b6da37b767ebf158611cb53cec7596ed5249d8c28b78a908`.
Neither user-supplied artifact exists as a Git blob in the available history.

Both ICDs contain the same build-ID string. The user-supplied ICD additionally
contains the `[Quasar-TLoU]` and DCC-reset diagnostic strings, along with
sampling and device-name compatibility option strings. Those strings are absent
from the recorded 0.4.9T ICD and occur in the available source history at
`c51958d88` and `f2dbda4ed` for 0.4.9AH. This suggests a later or separately
patched build. The exact source revision of the user-supplied ICD remains
unverified. The build-ID string alone cannot establish it.

## Failure-path correction

The current DMA-BUF import path could destroy the imported BO after
`radv_image_create_layout` failed and then destroy it again through the common
allocation failure cleanup. The recorded 0.4.9T source does not have this
layout-reconstruction branch. A failed metadata query could also leave the
metadata passed to layout creation uninitialized.

The candidate now checks the metadata query and routes the BO through the
common cleanup once. Android hardware-buffer import failures use the same
owner, including failures after importing additional planes. The host test
compiles the production DMA-BUF branch with injected import, metadata and
layout failures. It also checks the Android ownership and common cleanup
call sites. It does not execute a kernel ioctl or a GPU workload.

## Other paths under review

- The current queue code waits for Xclipse queue idle before replacing old
  preambles and scratch resources. Earlier RDR2 captures linked a timeout to
  a stale preamble on a different build. The current report has no matching
  boot log or fault address.
- The submission lock protects BO-list snapshots through the ioctl return.
  It does not establish that the GPU has completed execution. The installed
  Samsung kernel's BO lifetime behavior remains unverified.
- The Samsung layout-2 fallback calls `sec_mark_uncompressed` while
  querying a buffer layout. That function writes the DCC metadata. The
  [Linux dma-buf documentation](https://docs.kernel.org/6.0/driver-api/dma-buf.html)
  states that `DMA_BUF_IOCTL_SYNC` provides cache coherency and does not
  exclude concurrent device access. The call site has no explicit acquire
  fence. Whether this races on the device or affects the reported games is
  unknown. Changing the layout policy without checking compositor ownership
  and readback could regress swapchain rendering.
- The task/mesh emulation shares a device ring. Xclipse exposes one graphics
  queue when this path is enabled. The command stream emits synchronization
  around ring reuse. No evidence shows RDR2 uses this path.

The candidate fixes a real error-path defect. Its connection to a whole-device
reboot has not been established. The next useful evidence is the exact failing
ICD hash, game and approximate reboot time, plus existing boot reason and
pstore records. Keep those records private. No stress test or deliberate reboot
was run for this investigation.
