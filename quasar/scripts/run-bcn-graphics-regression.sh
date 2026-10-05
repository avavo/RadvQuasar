#!/system/bin/sh
set -eu
cd "${1:?isolated app-owned test directory}"
label=${2:?fresh label}
prefix=${PREFIX:?imagefs usr directory}
hooks=${NATIVE_LIBRARY_DIR:?app native library directory}
mkdir "$label"
export LD_LIBRARY_PATH="$PWD/layer:$prefix/lib:$hooks" LD_PRELOAD=/system/lib64/libcrypto.so
export VK_ICD_FILENAMES="$prefix/share/vulkan/icd.d/wrapper_icd.aarch64.json"
export VK_LAYER_PATH="$PWD/layer" VK_IMPLICIT_LAYER_PATH="$PWD/empty-implicit"
export WRAPPER_EMULATE_BCN=3 BCN_COMPUTE_AUTO=1 WRAPPER_RESOURCE_TYPE=auto
export ADRENOTOOLS_DRIVER_PATH="$PWD/" ADRENOTOOLS_DRIVER_NAME=geom2.so ADRENOTOOLS_HOOKS_PATH="$hooks"
export MESA_SHADER_CACHE_DISABLE=true
for mode in baseline hardened; do
    mkdir "$label/$mode"
    unset VK_INSTANCE_LAYERS ENABLE_BCN_COMPUTE
    if [ "$mode" = hardened ]; then export VK_INSTANCE_LAYERS=VK_LAYER_BCN_BCnLayer ENABLE_BCN_COMPUTE=1; fi
    for scene in $(./vkscenes list); do
        if ps -A | grep -Eiq 'Cuphead|gta_sa|RDR2'; then exit 2; fi
        cat /sys/kernel/gpu/gpu_info > "$label/$mode/gpu-before.txt"
        timeout -s KILL 45 ./vkscenes "loader:$prefix/lib/libvulkan.so" ./spv "$label/$mode" "$scene" > "$label/$mode/$scene.log" 2>&1
        cat /sys/kernel/gpu/gpu_info > "$label/$mode/gpu-after.txt"
        cmp -s "$label/$mode/gpu-before.txt" "$label/$mode/gpu-after.txt" || exit 1
    done
    echo "bcn_graphics_regression=COLLECTED mode=$mode game_tested=0"
done
