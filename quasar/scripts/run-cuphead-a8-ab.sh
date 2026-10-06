#!/system/bin/sh
set -eu
cd "${1:?private test directory}"
driver=${2:?named.so or stock}
format=${3:?a8 or r8}
label=${4:?fresh output directory}
case "$driver/$format" in named.so/a8|named.so/r8|stock/r8) ;; *) exit 2 ;; esac
case "$label" in ''|*[!a-zA-Z0-9_-]*) exit 2 ;; esac
if ps -A | grep -i '[C]uphead.exe' >/dev/null; then echo 'STOP game still present'; exit 2; fi
prefix=${PREFIX:?imagefs usr required}
hooks=${NATIVE_LIBRARY_DIR:?native hooks required}
mkdir "$label"
export LD_LIBRARY_PATH="$PWD/layer:$prefix/lib:$hooks" LD_PRELOAD=/system/lib64/libcrypto.so
export VK_ICD_FILENAMES="$prefix/share/vulkan/icd.d/wrapper_icd.aarch64.json"
export VK_LAYER_PATH="$PWD/layer" VK_IMPLICIT_LAYER_PATH="$PWD/empty-implicit"
export VK_INSTANCE_LAYERS=VK_LAYER_BCN_BCnLayer
export ENABLE_BCN_COMPUTE=1 BCN_COMPUTE_AUTO=1
export WRAPPER_EMULATE_BCN=3 WRAPPER_USE_BCN_CACHE=1 WRAPPER_RESOURCE_TYPE=auto
export MESA_SHADER_CACHE_DISABLE=true QUASAR_DIAG=0 RADV_XCLIPSE_ADPF=0 RADV_XCLIPSE_DRIVER_ID=samsung
unset ADRENOTOOLS_DRIVER_PATH ADRENOTOOLS_DRIVER_NAME ADRENOTOOLS_HOOKS_PATH
if [ "$driver" != stock ]; then
    export ADRENOTOOLS_DRIVER_PATH="$PWD/" ADRENOTOOLS_DRIVER_NAME="$driver" ADRENOTOOLS_HOOKS_PATH="$hooks"
fi
export TMPDIR="$PWD/$label"
cat /sys/kernel/gpu/gpu_info > "$label/gpu-before.txt"
set +e
timeout -s KILL 40 ./vk-a8-probe "loader:$prefix/lib/libvulkan.so" . "$format" core-large > "$label/probe.log" 2>&1
result=$?
set -e
cat /sys/kernel/gpu/gpu_info > "$label/gpu-after.txt"
grep -E '^A8|^a8_probe' "$label/probe.log" || true
if ! cmp -s "$label/gpu-before.txt" "$label/gpu-after.txt"; then
    echo "cuphead_a8_ab=STOP counters_changed=1 label=$label exit=$result"
    exit 4
fi
echo "cuphead_a8_ab=COMPLETE counters_changed=0 label=$label exit=$result"
exit "$result"
