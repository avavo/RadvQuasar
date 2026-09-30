#!/bin/sh
# P6 register-pressure and resource matrix for the RADV -> Quasar install path
# on the SM-S926B.
#
# test-abi-device.sh covers the workgroup axis with one load and one store.
# This covers the axis that axis cannot reach: several values live at once,
# more than two resources, and register/register arithmetic. Every Quasar case
# is followed by an ACO run of the same SPIR-V in the same ICD, so a PASS
# means both compilers produced the same answer -- ACO is a control, never a
# substitute.
#
# Each case reports exactly one of PASS, FAIL or UNSUPPORTED. A case expected
# to be refused that installs anyway is a FAIL, and UNSUPPORTED is never
# counted as a pass.
#
# Usage: test-p6-device.sh <device-dir> [serial] [adb]
# <device-dir> must already hold icd.so, vkl and spv/.
set -e
# P6.9d copy: identical, except that a run whose GPU readback is correct but which aborted in
# teardown (ac_destroy_perfcounters, pre-existing, see RESULTS) counts, and is marked
# [teardown abort]. The unmodified script is quasar/scripts/test-p6-device.sh.

dir="$1"
serial="${2:-RQCWC05E23D}"
adb="${3:-adb}"
[ -n "$dir" ] || { echo "usage: $0 <device-dir> [serial] [adb]" >&2; exit 2; }

pass=0; fail=0; unsup=0

# live <label> <spv> <lanes> <mode> <expect: run|refuse> [workgroups_x]
live() {
    label="$1"; spv="$2"; lanes="$3"; mode="$4"; expect="$5"; groups="${6:-1}"

    q=$("$adb" -s "$serial" shell \
        "cd $dir && RADV_QUASAR_INSTALL=1 MESA_SHADER_CACHE_DISABLE=true \
         ./vkl ./icd.so ./$spv $lanes $mode 0 $groups 2>&1" || true)

    installed=$(printf '%s' "$q" | grep -c 'program_installed=1' || true)
    refused=$(printf '%s' "$q" | grep -c 'fail_closed=1' || true)
    aco_used=$(printf '%s' "$q" | grep -c 'aco_compiled=1' || true)
    ok=$(printf '%s' "$q" | grep -c -E 'vk_compute_live=PASS|readback lanes=[0-9]+ wrong=0 guard_violations=0' || true)
    tq=$(printf '%s' "$q" | grep -c 'vk_compute_live=PASS' || true)
    reason=$(printf '%s' "$q" | sed -n 's/.*reason="\([^"]*\)".*/\1/p' | head -1)
    [ -n "$reason" ] || reason=$(printf '%s' "$q" | sed -n 's/.*EXPLICIT_REJECT: //p' | head -1)
    shape=$(printf '%s' "$q" | sed -n 's/.*XCLIPSE_NIR_EXPLICIT \(instrs=.*\)/\1/p' | head -1)
    vgprs=$(printf '%s' "$q" | sed -n 's/.*\(num_vgprs=[0-9]*\).*/\1/p' | head -1)
    qout=$(printf '%s' "$q" | sed -n 's/.*\(out_first=[0-9a-f]* out_last=[0-9a-f]*\).*/\1/p' | head -1)

    if [ "$aco_used" -ne 0 ]; then
        echo "FAIL        $label  -- ACO compiled the target shader"
        fail=$((fail + 1)); return
    fi

    case "$expect" in
    refuse)
        if [ "$installed" -eq 0 ] && [ "$refused" -ne 0 ]; then
            echo "UNSUPPORTED $label  -- ${reason:-no reason given}"
            unsup=$((unsup + 1))
        else
            echo "FAIL        $label  -- expected a fail-closed refusal, got an install"
            fail=$((fail + 1))
        fi
        return
        ;;
    esac

    if [ "$installed" -eq 0 ] || [ "$ok" -eq 0 ]; then
        echo "FAIL        $label  -- Quasar did not install and pass; ${reason:-no reason given}"
        fail=$((fail + 1)); return
    fi

    # ACO control: same SPIR-V, same ICD, no install flag. Its answer has to
    # match Quasar's word for word, not merely also be "a pass".
    a=$("$adb" -s "$serial" shell \
        "cd $dir && MESA_SHADER_CACHE_DISABLE=true \
         ./vkl ./icd.so ./$spv $lanes $mode 0 $groups 2>&1" || true)
    aok=$(printf '%s' "$a" | grep -c -E 'vk_compute_live=PASS|readback lanes=[0-9]+ wrong=0 guard_violations=0' || true)
    ta=$(printf '%s' "$a" | grep -c 'vk_compute_live=PASS' || true)
    aout=$(printf '%s' "$a" | sed -n 's/.*\(out_first=[0-9a-f]* out_last=[0-9a-f]*\).*/\1/p' | head -1)

    if [ "$aok" -eq 0 ]; then
        echo "FAIL        $label  -- ACO control did not pass, so the case is not trustworthy"
        fail=$((fail + 1)); return
    fi
    if [ "$qout" != "$aout" ]; then
        echo "FAIL        $label  -- Quasar and ACO disagree: [$qout] vs [$aout]"
        fail=$((fail + 1)); return
    fi
    td=""; [ "$tq" -eq 0 ] && td="$td [teardown abort: quasar]"; [ "$ta" -eq 0 ] && td="$td [teardown abort: aco]"
    echo "PASS        $label  $shape $vgprs (matches ACO)$td"
    pass=$((pass + 1))
}

echo "=== REGISTER PRESSURE / MULTIPLE RESOURCES ==="
live "3 resources, 2 loads, 2 adds, 3 live" spv/live3_64.spv 64 sum    run
live "3 resources, 2 loads, 4 adds, 4 live" spv/live4_64.spv 64 double run
# Eight independent values reduced at the end: none can be folded into
# another, so all eight have to survive. This is the case where num_vgprs
# stops being a small constant and starts moving the RSRC1 VGPRS field.
live "8 live values, 10 VGPRs"             spv/live8_64.spv 64 live8  run

# One shader per operation, each C[i] = op(A[i], B[i]). Every opcode was read
# out of an ACO binary compiled for this device, so the ACO control is both a
# correctness check and a check that the encoding was read correctly.
echo
echo "=== INTEGER ALU (VOP2 register/register) ==="
for op in sub and or xor min max shl lshr ashr; do
    live "$op" "alu/$op.spv" 64 "$op" run
done

echo
echo "=== INTEGER ALU (VOP1 / VOPC + VCC SELECT) ==="
live "not"               alu/not.spv   64 not     run
live "compare to 0/1"    alu/cmplt.spv 64 cmplt   run
live "compare + select"  alu/sel.spv   64 select  run

echo
echo "=== WORKGROUP ID / MULTI-WORKGROUP GRID ==="
live "TGID.x, 8 workgroups" workgroup_id.spv 64 wgid run 8

echo
echo "=== CONSTANT SWEEP (inline 1..64 and trailing literal) ==="
for k in 0 1 2 3 4 7 8 15 16 31 32 48 63 64 65 100; do
    live "add constant k=$k" "konst/k$k.spv" 64 "+$k" run
done

echo
echo "=== CONTROL FLOW THE NIR FLATTENS ==="
live "if/else -> bcsel"        cfg/if1.spv    64 if1    run
live "nested if -> two bcsel"  cfg/nested.spv 64 nested run
live "constant-trip loop"      cfg/loop4.spv  64 loop4  run
live "conditional store"       cfg/ifstore.spv 64 sum   refuse
live "variable-trip loop"      cfg/loopvar.spv 64 sum   refuse

echo
echo "=== SUMMARY ==="
echo "p6_device_matrix pass=$pass unsupported=$unsup fail=$fail"
[ "$fail" -eq 0 ]
