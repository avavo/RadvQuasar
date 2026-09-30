#!/bin/sh
# Compute test matrix for the RADV -> Quasar install path on the SM-S926B.
#
# Every case reports exactly one of PASS, FAIL or UNSUPPORTED.  UNSUPPORTED
# means the install refused the shape and said why, with program_installed=0
# and aco_compiled=0; it is never counted as a pass, and a case that was
# expected to be refused but installed anyway is a FAIL.
#
# Usage:
#   test-abi-device.sh <device-dir> [serial] [adb]
# where <device-dir> already holds libvulkan_radeon_abi.so, vkm and spv/,
# pushed by the caller.  Nothing here builds or pushes: this script only runs
# and classifies, so the same matrix can be re-run against any ICD.
set -e
# P6.9d copy: identical, except that a run whose GPU readback is correct but which aborted in
# teardown (ac_destroy_perfcounters, pre-existing, see RESULTS) counts, and is marked
# [teardown abort]. The unmodified script is quasar/scripts/test-abi-device.sh.

dir="$1"
serial="${2:-RQCWC05E23D}"
adb="${3:-adb}"
[ -n "$dir" ] || { echo "usage: $0 <device-dir> [serial] [adb]" >&2; exit 2; }

pass=0; fail=0; unsup=0

# run <label> <spv> <lanes> <subgroup|-> <expect: run|refuse>
run() {
    label="$1"; spv="$2"; lanes="$3"; sg="$4"; expect="$5"
    arg=""
    [ "$sg" = "-" ] || arg="$sg"
    out=$("$adb" -s "$serial" shell \
        "cd $dir && RADV_QUASAR_INSTALL=1 MESA_SHADER_CACHE_DISABLE=true \
         ./vkm ./libvulkan_radeon_abi.so ./spv/$spv $lanes $arg 2>&1" || true)

    installed=$(printf '%s' "$out" | grep -c 'program_installed=1' || true)
    refused=$(printf '%s' "$out" | grep -c 'fail_closed=1' || true)
    aco=$(printf '%s' "$out" | grep -c 'aco_compiled=1' || true)
    ok=$(printf '%s' "$out" | grep -c -E 'vk_compute_matrix=PASS|readback lanes=[0-9]+ wrong=0 guard_violations=0' || true)
    tq=$(printf '%s' "$out" | grep -c 'vk_compute_matrix=PASS' || true)
    reason=$(printf '%s' "$out" | sed -n 's/.*reason="\([^"]*\)".*/\1/p' | head -1)
    [ -n "$reason" ] || reason=$(printf '%s' "$out" | sed -n 's/.*EXPLICIT_REJECT: //p' | head -1)
    cfg=$(printf '%s' "$out" | sed -n 's/.*\(exec_size=[0-9]*\).*\(rsrc3=0x[0-9a-f]*\).*/\1 \2/p' | head -1)

    if [ "$aco" -ne 0 ]; then
        echo "FAIL        $label  -- ACO compiled the target shader"
        fail=$((fail + 1)); return
    fi
    case "$expect" in
    run)
        if [ "$installed" -ne 0 ] && [ "$ok" -ne 0 ]; then
            td=""; [ "$tq" -eq 0 ] && td=" [teardown abort]"
            echo "PASS        $label  $cfg$td"
            pass=$((pass + 1))
        else
            echo "FAIL        $label  -- expected to install and run; ${reason:-no reason given}"
            fail=$((fail + 1))
        fi
        ;;
    refuse)
        if [ "$installed" -eq 0 ] && [ "$refused" -ne 0 ]; then
            echo "UNSUPPORTED $label  -- ${reason:-no reason given}"
            unsup=$((unsup + 1))
        else
            echo "FAIL        $label  -- expected a fail-closed refusal, got an install"
            fail=$((fail + 1))
        fi
        ;;
    esac
}

echo "=== DISPATCH (one workgroup, wave64 unless stated) ==="
run "1x1x1   wave64"        add1_1.spv     1    64 run
run "1x1x1   driver wave"   add1_1.spv     1    -  refuse
run "32x1x1  wave64"        add1_32.spv    32   64 run
run "32x1x1  driver wave"   add1_32.spv    32   -  refuse
run "64x1x1"                add1_64.spv    64   -  run
run "64x1x1  wave32 forced" add1_64.spv    64   32 refuse
run "128x1x1"               add1_128.spv   128  -  run
run "256x1x1"               add1_256.spv   256  -  run
run "512x1x1"               add1_512.spv   512  -  run
run "1024x1x1"              add1_1024.spv  1024 -  run
run "8x8x1"                 add1_8x8.spv   64   -  run

echo
echo "=== ACO must still work in the same ICD ==="
out=$("$adb" -s "$serial" shell \
    "cd $dir && MESA_SHADER_CACHE_DISABLE=true \
     ./vkm ./libvulkan_radeon_abi.so ./spv/add1_8x8.spv 64 2>&1" || true)
if printf '%s' "$out" | grep -q -E 'vk_compute_matrix=PASS|readback lanes=[0-9]+ wrong=0 guard_violations=0'; then
    echo "PASS        ACO independently compiles the 8x8x1 shader"
    pass=$((pass + 1))
else
    echo "FAIL        ACO regression"
    fail=$((fail + 1))
fi

echo
echo "abi_device_matrix pass=$pass unsupported=$unsup fail=$fail"
[ "$fail" -eq 0 ]
