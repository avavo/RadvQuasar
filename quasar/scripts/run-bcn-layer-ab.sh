#!/system/bin/sh
# BC3 upload A/B through the Wrapper ICD with a chosen bcn_layer build (run via run-as in the app dir).
# usage: run-layer-ab.sh <test dir> <layer dir|installed> <stock|quasar> <label> [format] [variant]
# AB_WRAPPER_EMULATE_BCN overrides the Wrapper BCn mode (default 3, as Ludashi sets it);
# AB_DRIVER_SO picks the Quasar SO in the test dir (default visual4.so).
set -eu
cd "${1:?test directory}"
layer=${2:?layer dir or installed}
driver=${3:?stock or quasar}
label=${4:?fresh label}
format=${5:-bc3}
variant=${6:-tight}
if ps -A | grep -i '[C]uphead.exe' >/dev/null; then echo 'STOP game still present'; exit 2; fi
mkdir "$label"
prefix=/data/user/0/com.ludashi.benchmark/files/imagefs/usr
hooks=/data/app/~~PMZsHiFNJoUD2mvq5iZMQg==/com.ludashi.benchmark-DFdTHanPUvAQ4EnqePnGNQ==/lib/arm64
[ "$layer" = installed ] && layer="$prefix/share/vulkan/implicit_layer.d"
export LD_LIBRARY_PATH="$prefix/lib:$hooks" LD_PRELOAD=/system/lib64/libcrypto.so
export VK_ICD_FILENAMES="$prefix/share/vulkan/icd.d/wrapper_icd.aarch64.json"
# only the chosen copy of the layer: explicit path, no implicit search
export VK_LAYER_PATH="$layer" VK_IMPLICIT_LAYER_PATH="$PWD/empty-implicit"
mkdir -p empty-implicit
export VK_INSTANCE_LAYERS=VK_LAYER_BCN_BCnLayer VK_LOADER_DEBUG=layer
export ENABLE_BCN_COMPUTE=1 BCN_COMPUTE_AUTO=1
export WRAPPER_RESOURCE_TYPE=auto WRAPPER_EMULATE_BCN=${AB_WRAPPER_EMULATE_BCN:-3}
export MESA_SHADER_CACHE_DISABLE=true QUASAR_DIAG=0
unset ADRENOTOOLS_DRIVER_PATH ADRENOTOOLS_DRIVER_NAME ADRENOTOOLS_HOOKS_PATH
if [ "$driver" = quasar ]; then
    export ADRENOTOOLS_DRIVER_PATH="$PWD/" ADRENOTOOLS_DRIVER_NAME=${AB_DRIVER_SO:-visual4.so}
    export ADRENOTOOLS_HOOKS_PATH="$hooks"
fi
for api in legacy core khr; do
    mkdir "$label/$api"
    export TMPDIR="$PWD/$label/$api"
    cat /sys/kernel/gpu/gpu_info > "$label/$api/gpu-before.txt"
    set +e
    timeout -s KILL 40 ./vk-bcn-pattern-probe "loader:$prefix/lib/libvulkan.so" . "$format" "$variant" "$api" > "$label/$api/probe.log" 2>&1
    result=$?
    set -e
    lib=$(grep -o 'Loading layer library [^ ]*' "$label/$api/probe.log" | sort -u | tr '\n' ' ')
    echo "$label $api exit=$result layer=[$lib] $(grep -E '^bcn_pattern' "$label/$api/probe.log")"
    cat /sys/kernel/gpu/gpu_info > "$label/$api/gpu-after.txt"
    cmp -s "$label/$api/gpu-before.txt" "$label/$api/gpu-after.txt" || { echo 'STOP GPU counters changed'; exit 1; }
    [ "$result" -eq 0 ] || [ "$result" -eq 1 ] || [ "$result" -eq 3 ] || exit 1
done
