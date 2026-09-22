#!/data/data/com.termux/files/usr/bin/sh
# Quasar diagnostic collector -- run from Termux with root (su available).
#
# Collects device/GPU identity, kernel logs, debugfs contents, and a real
# offscreen-triangle run (with the RADV_XCLIPSE instrumentation this project
# already built) into one .txt per topic, then zips everything into the
# normal Downloads folder.
#
# Usage:
#   pkg install root-repo -y   # if 'su' is not already available in Termux
#   termux-setup-storage       # once, so Downloads is reachable; allow the prompt
#   cd quasar-diag-pkg/payload
#   sh collect.sh
#
# Nothing here modifies the device. Every command is best-effort: a missing
# path or a permission refusal writes a note into that topic's .txt instead
# of stopping the script.
#
# This script expects three files alongside it, none of which are tracked in
# this repository (icd.so is ~110MB, and a single-run build is not the kind
# of artifact that belongs in git): `vktri` (built from
# tools/vk-triangle-offscreen.c for aarch64-linux-android34), `icd.so` (the
# proven RADV/Quasar ICD build), and `triangle.vert.spv`/`triangle.frag.spv`
# (compiled from tests/graphics/triangle.{vert,frag}). Built and packaged
# together as a deliverable zip when handing this to someone else's device.
#
# Written 2026-09-22 for a device other than the S926B (root access on the
# S926B itself was not available in that session). Works on any arm64
# Android device: if the target has no AMD/Xclipse-compatible GPU node, the
# vktri runs fail cleanly and the rest of the collection (chip identity,
# kernel log, debugfs) still completes.

set -u
here="$(cd "$(dirname "$0")" && pwd)"
stamp="$(date +%Y%m%d-%H%M%S)"
out="$here/quasar-diag-$stamp"
mkdir -p "$out"

# Prefer a real root shell; fall back to unprivileged (still collects what it can).
if command -v su >/dev/null 2>&1 && su -c 'id' >/dev/null 2>&1; then
    AS_ROOT() { su -c "$*"; }
    echo "root: available"
else
    AS_ROOT() { sh -c "$*"; }
    echo "root: NOT available -- continuing unprivileged, some files will be empty"
fi

note() { echo "-- $1 --"; }

# 1. Device and chip identity.
{
    note "getprop (all)"
    getprop 2>&1
    echo
    note "uname -a"
    uname -a 2>&1
    echo
    note "/proc/cpuinfo"
    cat /proc/cpuinfo 2>&1
    echo
    note "/proc/version"
    cat /proc/version 2>&1
} > "$out/00_device_info.txt" 2>&1

# 2. GPU node identity: which render nodes exist, and their sysfs uevent.
{
    note "ls -la /dev/dri /dev/kgsl* /dev/mali*"
    ls -la /dev/dri 2>&1
    ls -la /dev/kgsl* 2>&1
    ls -la /dev/mali* 2>&1
    echo
    note "ls -la /sys/class/drm"
    ls -la /sys/class/drm 2>&1
    for d in /sys/class/drm/*/device; do
        [ -e "$d" ] || continue
        note "uevent: $d"
        cat "$d/uevent" 2>&1
    done
} > "$out/01_gpu_identity.txt" 2>&1

# 3. debugfs: list everything GPU-related that root can see. Samsung's sgpu
# driver is a fork of amdgpu; if any of amdgpu's usual debugfs nodes survived,
# this is where they would be.
{
    note "AS_ROOT find /sys/kernel/debug (maxdepth 5)"
    AS_ROOT "find /sys/kernel/debug -maxdepth 5 2>&1"
    echo
    note "AS_ROOT find /sys/kernel/debug -iname matching gpu/sgpu/amdgpu/dri"
    AS_ROOT "find /sys/kernel/debug -iname '*gpu*' -o -iname '*dri*' 2>&1"
} > "$out/02_debugfs_listing.txt" 2>&1

# 4. Dump the contents of anything debugfs turned up that looks safe to read
# (skip anything whose name suggests it is a trigger/write-only node).
{
    AS_ROOT "find /sys/kernel/debug -iname '*gpu*' -o -iname '*dri*' -o -iname '*sgpu*'" 2>/dev/null |
    while IFS= read -r p; do
        case "$p" in
            *reset*|*recover*|*trigger*|*hang*) note "SKIPPED (looks like a trigger node): $p"; continue ;;
        esac
        note "cat $p"
        AS_ROOT "cat '$p' 2>&1" | head -c 20000
        echo
    done
} > "$out/03_debugfs_gpu_dump.txt" 2>&1

# 5. Kernel log. dmesg is usually root-only; /proc/kmsg is a fallback.
{
    note "AS_ROOT dmesg"
    AS_ROOT "dmesg 2>&1" | tail -c 200000
    echo
    note "logcat -b kernel -d"
    logcat -b kernel -d 2>&1 | tail -c 200000
} > "$out/04_kernel_log.txt" 2>&1

# 6. Run the actual offscreen-triangle harness against our bundled, proven
# RADV/Quasar ICD, with every diagnostic knob this project has built turned on.
setprop debug.radv_xclipse_log 2 2>/dev/null
logcat -c 2>/dev/null
{
    note "chip identity before the run"
    getprop ro.soc.model 2>&1
    getprop ro.hardware 2>&1
    getprop ro.board.platform 2>&1
    echo
    note "vktri run (ACO baseline, no Quasar install, linear image + pipeline-statistics probe)"
    RADV_XCLIPSE_LOG=2 RADV_XCLIPSE_RUNCHECK=1 QUASAR_QUERY_PROBE=1 QUASAR_LINEAR_IMAGE=1 \
        "$here/vktri" "$here/icd.so" "$here/triangle.vert.spv" "$here/triangle.frag.spv" 2>&1
    echo "exit_code=$?"
} > "$out/05_vktri_run.txt" 2>&1

# 7. Whatever the RADV_XCLIPSE instrumentation logged for that exact run.
{
    note "logcat -d -s RADV_XCLIPSE (right after the run above)"
    logcat -d -s RADV_XCLIPSE 2>&1
} > "$out/06_radv_xclipse_log.txt" 2>&1

# 8. A second run with the big-triangle / query-probe combo, in case the
# first shader silently failed to build on this device (different chip).
{
    note "vktri run (8x-oversized triangle, same probes)"
    RADV_XCLIPSE_LOG=2 QUASAR_QUERY_PROBE=1 QUASAR_LINEAR_IMAGE=1 QUASAR_BIG_TRIANGLE=1 \
        "$here/vktri" "$here/icd.so" "$here/triangle.vert.spv" "$here/triangle.frag.spv" 2>&1
    echo "exit_code=$?"
} > "$out/07_vktri_run_big_triangle.txt" 2>&1

# Zip everything. Fall back to tar.gz if 'zip' is not installed in Termux.
archive_base="quasar-diag-$stamp"
made=""
if command -v zip >/dev/null 2>&1; then
    ( cd "$out/.." && zip -r -q "$archive_base.zip" "$(basename "$out")" ) && made="$out.zip"
fi
if [ -z "$made" ]; then
    ( cd "$out/.." && tar czf "$archive_base.tar.gz" "$(basename "$out")" ) && made="$out.tar.gz"
fi

# Land the archive in the normal Downloads folder.
dl="/sdcard/Download"
if [ -d "$dl" ] && [ -n "$made" ]; then
    cp "$made" "$dl/" && echo "wrote: $dl/$(basename "$made")"
else
    echo "could not confirm $dl exists; archive is at: $made"
fi
