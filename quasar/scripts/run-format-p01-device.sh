#!/system/bin/sh
set -eu
task=${1:?fresh task directory required}
stage=${2:?stage directory required}
mode=${3:?baseline, stock, final or wrapper required}
guard() {
    if ps -A -o COMM | grep -Eiq '^(re2\.exe|Cuphead(\.exe)?|gta_sa(\.exe)?|GTAIV\.exe|GTA5\.exe|RDR2\.exe|wineserver)$'; then
        echo 'STOP game active'
        exit 2
    fi
}
guard
if [ "$mode" = baseline ]; then
    [ ! -e "$task" ]
    mkdir -p "$task"
    cp "$stage/"* "$task/"
    chmod 755 "$task/vk-format-audit-probe" "$task/vk-rgb8-probe" "$task/collector"
fi
cd "$task"
export LD_LIBRARY_PATH=/data/user/0/com.winlator.vanilla/files/imagefs/usr/lib
export MESA_SHADER_CACHE_DIR="$task/shader-cache"
export MESA_SHADER_CACHE_MAX_SIZE=32MB
export RADV_XCLIPSE_DRIVER_ID=radv RADV_XCLIPSE_ADPF=0
run() {
    name=$1
    shift
    guard
    [ ! -e "$name.log" ]
    cat /sys/kernel/gpu/gpu_info > "$name.before"
    result=0
    timeout -s KILL 45 "$@" > "$name.log" 2>&1 || result=$?
    cat /sys/kernel/gpu/gpu_info > "$name.after"
    cmp -s "$name.before" "$name.after" || { echo "STOP GPU counters changed: $name"; exit 1; }
    echo "$name exit=$result"
    if [ "$result" -ne 0 ]; then tail -n 12 "$name.log"; exit "$result"; fi
}
if [ "$mode" = baseline ]; then
    run baseline-collector ./collector "$PWD/vulkan.baseline.so" baseline-report.json
    run baseline-audit ./vk-format-audit-probe "$PWD/vulkan.baseline.so"
elif [ "$mode" = stock ]; then
    run stock-system-ops env LD_LIBRARY_PATH= ./vk-rgb8-probe loader:/system/lib64/libvulkan.so . ops-stock
elif [ "$mode" = final ]; then
    prefix=${4:?unique result prefix required}
    [ ! -e "$prefix-inputs.sha256" ]
    sha256sum vulkan.final.so vk-format-audit-probe vk-rgb8-probe collector > "$prefix-inputs.sha256"
    export RADV_XCLIPSE_RGB8=0
    run "$prefix-disabled-audit" ./vk-format-audit-probe "$PWD/vulkan.final.so"
    unset RADV_XCLIPSE_RGB8
    run "$prefix-collector" ./collector "$PWD/vulkan.final.so" "$prefix-report.json"
    run "$prefix-audit" ./vk-format-audit-probe "$PWD/vulkan.final.so"
    run "$prefix-rgb8" ./vk-rgb8-probe "$PWD/vulkan.final.so" . rgb8
    run "$prefix-ops" ./vk-rgb8-probe "$PWD/vulkan.final.so" . ops
    run "$prefix-rgba" ./vk-rgb8-probe "$PWD/vulkan.final.so" . rgba8
elif [ "$mode" = wrapper ]; then
    hooks=${4:?Android native library directory required}
    export LD_LIBRARY_PATH="/data/user/0/com.winlator.vanilla/files/imagefs/usr/lib:$hooks"
    export LD_PRELOAD=/system/lib64/libcrypto.so
    export VK_ICD_FILENAMES=/data/user/0/com.winlator.vanilla/files/imagefs/usr/share/vulkan/icd.d/wrapper_icd.aarch64.json
    export ADRENOTOOLS_DRIVER_PATH="$task/" ADRENOTOOLS_DRIVER_NAME=vulkan.final.so ADRENOTOOLS_HOOKS_PATH="$hooks"
    export DISABLE_BCN_COMPUTE=1 WRAPPER_EMULATE_BCN=0 WRAPPER_ASTC_8x8=0
    unset RADV_XCLIPSE_RGB8 RADV_XCLIPSE_DRIVER_ID
    driver=loader:/data/user/0/com.winlator.vanilla/files/imagefs/usr/lib/libvulkan.so
    run wrapper-audit ./vk-format-audit-probe "$driver"
    run wrapper-rgb8 ./vk-rgb8-probe "$driver" . rgb8
    run wrapper-ops ./vk-rgb8-probe "$driver" . ops
elif [ "$mode" = candidate ]; then
    export RADV_XCLIPSE_RGB8=0
    run candidate-disabled-audit ./vk-format-audit-probe "$PWD/vulkan.candidate.so"
    export RADV_XCLIPSE_RGB8=1
    run candidate-collector ./collector "$PWD/vulkan.candidate.so" candidate-report.json
    run candidate-audit ./vk-format-audit-probe "$PWD/vulkan.candidate.so"
    run candidate-rgb8 ./vk-rgb8-probe "$PWD/vulkan.candidate.so" . rgb8
    run candidate-rgba ./vk-rgb8-probe "$PWD/vulkan.candidate.so" . rgba8
else
    exit 2
fi
echo "format_p01=$mode-complete"
