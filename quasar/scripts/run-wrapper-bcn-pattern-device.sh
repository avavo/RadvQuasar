#!/system/bin/sh
set -eu
cd "${1:?fresh app-owned test directory required}"
icd=${2:?absolute ICD path or stock required}
label=${3:?fresh label required}
prefix=${PREFIX:?installed imagefs usr directory required}
hooks=${NATIVE_LIBRARY_DIR:?installed app native library directory required}
export LD_LIBRARY_PATH="$prefix/lib:$hooks" LD_PRELOAD=/system/lib64/libcrypto.so
export VK_ICD_FILENAMES="$prefix/share/vulkan/icd.d/wrapper_icd.aarch64.json"
export VK_LAYER_PATH="$prefix/share/vulkan/implicit_layer.d"
export VK_INSTANCE_LAYERS=VK_LAYER_BCN_BCnLayer VK_LOADER_DEBUG=layer
export ENABLE_BCN_COMPUTE=1 BCN_COMPUTE_AUTO=1
export WRAPPER_RESOURCE_TYPE=auto WRAPPER_EMULATE_BCN=3
unset ADRENOTOOLS_DRIVER_PATH ADRENOTOOLS_DRIVER_NAME ADRENOTOOLS_HOOKS_PATH
if [ "$icd" != stock ]; then
    [ -f "$icd" ] || exit 2
    export ADRENOTOOLS_DRIVER_PATH="${icd%/*}/" ADRENOTOOLS_DRIVER_NAME="${icd##*/}"
    export ADRENOTOOLS_HOOKS_PATH="$hooks"
fi
sh ./run-bcn-pattern-device.sh "$PWD" "loader:$prefix/lib/libvulkan.so" "$label"
for log in "$label"/*.log; do
    grep -q 'Insert instance layer "VK_LAYER_BCN_BCnLayer"' "$log" || exit 1
    grep -q 'device: Wrapper(' "$log" || grep -q 'Wrapper(' "$log" || exit 1
done
printf 'wrapper_bcn_pattern_run=COMPLETE label=%s layer_activation=explicit game_tested=0\n' "$label"
