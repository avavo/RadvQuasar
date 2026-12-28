# Reported system reboots on recent Quasar builds

The user reports that the recent GitHub driver reboots the phone during RDR2
and other games, while the 0.4.9T package does not. The exact failing archive,
settings and reboot log have not been captured for this report. The latest
formal release at the time of this review was v0.5.7. Main also contains
unreleased 0.5.8 candidates.

## Source review

- Compared the 0.4.9T source revision `6c31e3a7` with the v0.5.7 tag
  `635c155f` and the current candidate. The exact correspondence between the
  local 0.4.9T ZIP and that source revision has not been independently proven.
- The newer BO creation failure path could issue duplicate VA unmap ioctls
  after a padding-map or global-list failure. Its padding rollback also used
  a fixed 4 KiB address calculation. The candidate now unmaps each successful
  mapping once using the device VA alignment. Allocation tracking starts after
  the fallible global-list insertion.
- Normal BO destruction now passes the original main mapping size separately
  from the padding mapping. The previous code passed the full reserved VA
  range for the main mapping. Both the older and newer source contained this
  pattern, so this change alone does not explain the reported regression.
- [Upstream Linux AMDGPU](https://github.com/torvalds/linux/blob/master/drivers/gpu/drm/amd/amdgpu/amdgpu_gem.c)
  handles unmap by start address. The exact behavior of
  the installed Samsung SGPU kernel is unverified. The duplicate ioctl may
  fail; its presence does not prove a GPU fault or a reboot.
- Earlier 0.4.9h/i captures recorded an S2MPU-blocked GPU write, a graphics
  timeout and failed recovery, with a watchdog reset on i. That older evidence
  does not identify the cause of the new report. See the
  [earlier investigation](rdr2-reinicio-jim-20261212.md).
- The 940 imported-BO residency shortcut and user-pointer policy existed in
  the 0.4.9T source as well. Their interaction with the installed kernel remains
  unverified. No indiscriminate BO-list policy change was made.

## Validation and next evidence

The host regression test exercises the production unmap helper with 4 KiB
and 64 KiB VA alignment and injected ioctl recording. It also checks the
creation and destruction call sites. This does not run the kernel or GPU.
Android and Linux builds passed CI and their archive and ICD hashes were
checked locally. No current device was connected during this review. No reboot,
game, or stress workload was induced. No new PGO training was performed.

Keep the reported stable 0.4.9T build for normal use while investigating.
After reconnecting ADB, collect existing boot reasons and available pstore
records read-only. Access may require the device's existing root permission.
Keep raw logs and addresses private. Useful commands are

```sh
adb devices -l
adb shell getprop sys.boot.reason
adb shell getprop ro.boot.bootreason
adb shell cat /proc/uptime
adb shell ls -l /sys/fs/pstore
```

If already rooted and authorized, `adb shell su -c "ls -l /sys/fs/pstore"`
can check for accessible records. The exact failing ICD SHA-256, package
variant, game and approximate reboot time will help correlate a capture.
A generic boot reason or an empty pstore does not establish the cause.
