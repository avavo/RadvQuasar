#!/system/bin/sh
# Positive controls for the diag3 classification and the present-path A/B, on the device.
#   sh run-diag3-controls-device.sh <fresh-dir> <diag3.so> <diag3-avail.so>
# The fresh dir must contain vk-stall-probe, stall.comp.spv, vk-image-memory-probe and the two
# image-memory SPIR-V files. Every run stays below the 5 s gfx job timeout; refuses to run next to
# Cuphead/GTA SA.
set -u
cd "${1:?fresh directory}" || exit 1
D3=${2:?diag3 icd}
AV=${3:?diag3-avail icd}
[ ! -e controls ] || exit 2
mkdir -p controls/diag || exit 1
export MESA_SHADER_CACHE_DISABLE=true
export QUASAR_DIAG_DIR="$PWD/controls/diag"
busy() { ps -A -o NAME,ARGS | grep -Eqi 'Cuphead\.exe|gta_sa\.exe'; }
run() {
    tag=$1
    shift
    if busy; then echo "STOP game running"; exit 2; fi
    timeout -s KILL 60 "$@" > "controls/$tag.log" 2>&1
    printf '%s exit=%s\n' "$tag" "$?" | tee -a controls/exits.txt
}
# 1. Executing vs dependency signatures (compute ring busy, gfx CS behind a pending dependency).
QUASAR_DIAG_STAT_MS=250 QUASAR_DIAG_STALL_MS=500 run stall-stock ./vk-stall-probe system stall.comp.spv 1200
QUASAR_DIAG_STAT_MS=250 QUASAR_DIAG_STALL_MS=500 run stall-diag3 ./vk-stall-probe "$D3" stall.comp.spv 1200
# 2. Present-shaped empty submit after an ~800 ms dispatch: how long does the submit call block?
for i in 1 2 3; do
    run "zero-stock-$i" ./vk-stall-probe system stall.comp.spv 800 zero
    run "zero-diag3-$i" ./vk-stall-probe "$D3" stall.comp.spv 800 zero
    run "zero-avail-$i" ./vk-stall-probe "$AV" stall.comp.spv 800 zero
done
# 3. Forensic + post-mortem path without a GPU hang (synthetic fault after 20 CS).
QUASAR_DIAG_STAT_MS=500 QUASAR_DIAG_SELFTEST_AFTER_CS=20 QUASAR_DIAG_POSTMORTEM_MS=2500 \
    run selftest-diag3 ./vk-image-memory-probe "$D3" . 32 256
grep -H '^ZERO' controls/zero-*.log > controls/zero-summary.txt
printf 'controls_diag3=COLLECTED\n'
