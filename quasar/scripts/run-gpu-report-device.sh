#!/system/bin/sh
set -eu
cd "${1:?fresh diagnostic directory required}"
[ -f vulkan.quasar.so ] && [ -f vk-vertex-stall-probe ] && [ -f diag-logger-selftest ] || exit 2
[ ! -e controls ] || exit 2
mkdir -p controls/diag controls/snapshot
export QUASAR_DIAG=1 QUASAR_DIAG_BPMD=0 QUASAR_DIAG_DIR="$PWD/controls/diag"
export MESA_SHADER_CACHE_DISABLE=true
run() {
    label=$1
    shift
    if ps -A -o COMM | grep -Eqi '^[[:space:]]*\[?(Cuphead|gta_sa)(\.exe)?\]?[[:space:]]*$'; then
        echo 'STOP game running'
        exit 2
    fi
    cat /sys/kernel/gpu/gpu_info > "controls/$label.gpu-before.txt"
    set +e
    timeout -s KILL 45 "$@" > "controls/$label.log" 2>&1
    code=$?
    set -e
    printf '%s exit=%s\n' "$label" "$code" | tee -a controls/exits.txt
    cat /sys/kernel/gpu/gpu_info > "controls/$label.gpu-after.txt"
    cmp -s "controls/$label.gpu-before.txt" "controls/$label.gpu-after.txt" || { echo 'STOP GPU error counters changed'; exit 1; }
    [ "$code" -eq 0 ] || { cat "controls/$label.log"; exit 1; }
}
run logger-off env QUASAR_DIAG=0 ./diag-logger-selftest disabled
run logger-on ./diag-logger-selftest
run snapshot env RADV_XCLIPSE_DUMP_DIR="$PWD/controls/snapshot" QUASAR_DIAG_SNAPSHOT_CS=1 \
    ./vk-vertex-stall-probe "$PWD/vulkan.quasar.so" . library aligned
run recorder env QUASAR_DIAG_SELFTEST_AFTER_CS=2 QUASAR_DIAG_POSTMORTEM_MS=0 \
    ./vk-vertex-stall-probe "$PWD/vulkan.quasar.so" . library aligned
run vertex sh ./run-vertex-stall-device.sh "$PWD" "$PWD/vulkan.quasar.so" vertex-auto-trace
run finite-dependency env QUASAR_DIAG_GPU_TRACE=0 QUASAR_DIAG_STAT_MS=100 QUASAR_DIAG_STALL_MS=100 \
    ./vk-stall-probe "$PWD/vulkan.quasar.so" stall.comp.spv 800
run regression sh ./run-vertex-regression-device.sh "$PWD"
printf 'gpu_report_controls=COLLECTED gpu_hang_tested=0 game_tested=0\n'
