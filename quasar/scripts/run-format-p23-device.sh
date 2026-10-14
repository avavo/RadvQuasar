#!/system/bin/sh
set -eu
task=${1:?task directory required}
stage=${2:?stage directory required}
mode=${3:?init, private, ahb or stock required}
prefix=${4:?unique result prefix required}
case "$prefix" in ''|*[!a-zA-Z0-9_-]*) exit 2 ;; esac
guard() {
    if ps -A -o COMM | grep -Eiq '^(re2\.exe|Cuphead(\.exe)?|gta_sa(\.exe)?|GTAIV\.exe|GTA5\.exe|RDR2\.exe|wineserver)$'; then
        echo 'STOP game active'; exit 2
    fi
}
guard
if [ "$mode" = init ]; then
    [ ! -e "$task" ]; mkdir -p "$task"; cp "$stage/"* "$task/"; chmod 755 "$task/video-probe"
    exit 0
fi
cd "$task"
export LD_LIBRARY_PATH=/data/user/0/com.winlator.vanilla/files/imagefs/usr/lib
export MESA_SHADER_CACHE_DIR="$task/shader-cache" MESA_SHADER_CACHE_MAX_SIZE=32MB
export RADV_XCLIPSE_DRIVER_ID=radv RADV_XCLIPSE_ADPF=0
[ ! -e "$prefix.log" ]; [ ! -e "$prefix" ]; mkdir "$prefix"
sha256sum vulkan.test.so video-probe ./*.spv > "$prefix-inputs.sha256"
cat /sys/kernel/gpu/gpu_info > "$prefix.before"
driver="$PWD/vulkan.test.so"
if [ "$mode" = stock ]; then
    export LD_LIBRARY_PATH=
    driver=loader:/system/lib64/libvulkan.so
    mode=${5:?private or ahb required}
elif [ "$mode" = wrapper ]; then
    mode=${5:?private, ahb or pvrtc required}
    hooks=${6:?Android native library directory required}
    export LD_LIBRARY_PATH="/data/user/0/com.winlator.vanilla/files/imagefs/usr/lib:$hooks"
    export LD_PRELOAD=/system/lib64/libcrypto.so
    export VK_ICD_FILENAMES=/data/user/0/com.winlator.vanilla/files/imagefs/usr/share/vulkan/icd.d/wrapper_icd.aarch64.json
    export ADRENOTOOLS_DRIVER_PATH="$task/" ADRENOTOOLS_DRIVER_NAME=vulkan.test.so ADRENOTOOLS_HOOKS_PATH="$hooks"
    export DISABLE_BCN_COMPUTE=1 WRAPPER_EMULATE_BCN=0 WRAPPER_ASTC_8x8=0
    unset RADV_XCLIPSE_DRIVER_ID
    driver=loader:/data/user/0/com.winlator.vanilla/files/imagefs/usr/lib/libvulkan.so
fi
result=0
timeout -s KILL 60 ./video-probe "$driver" . "$mode" "$prefix" > "$prefix.log" 2>&1 || result=$?
cat /sys/kernel/gpu/gpu_info > "$prefix.after"
echo "$prefix exit=$result"
tail -n 6 "$prefix.log"
cmp -s "$prefix.before" "$prefix.after" || { echo 'STOP GPU counters changed'; exit 1; }
exit "$result"
