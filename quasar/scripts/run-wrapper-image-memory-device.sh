#!/system/bin/sh
set -u
cd "${1:?fresh app-owned test directory required}" || exit 1
icd=${2:?absolute ICD path or stock required}
prefix=${PREFIX:?installed imagefs usr directory required}
hooks=${NATIVE_LIBRARY_DIR:?installed app native library directory required}
[ ! -e wrapper-bcn.log ] || exit 2
if ps -A -o NAME | grep -Eqi 'Cuphead|gta_sa'; then
    printf 'STOP game running; no concurrent GPU probe\n'
    exit 2
fi
export LD_LIBRARY_PATH="$prefix/lib:$hooks"
export VK_ICD_FILENAMES="$prefix/share/vulkan/icd.d/wrapper_icd.aarch64.json"
export VK_LAYER_PATH="$prefix/share/vulkan/implicit_layer.d"
export VK_INSTANCE_LAYERS=VK_LAYER_BCN_BCnLayer
export VK_LOADER_DEBUG=layer
export ENABLE_BCN_COMPUTE=1 BCN_COMPUTE_AUTO=1
export WRAPPER_RESOURCE_TYPE=auto WRAPPER_EMULATE_BCN=3
export QUASAR_PROBE_BCN=1 MESA_SHADER_CACHE_DISABLE=true
unset ADRENOTOOLS_DRIVER_PATH ADRENOTOOLS_DRIVER_NAME ADRENOTOOLS_HOOKS_PATH
if [ "$icd" != stock ]; then
    [ -f "$icd" ] || exit 2
    export ADRENOTOOLS_DRIVER_PATH="${icd%/*}/"
    export ADRENOTOOLS_DRIVER_NAME="${icd##*/}"
    export ADRENOTOOLS_HOOKS_PATH="$hooks"
fi
chmod 755 vk-image-memory-probe || exit 1
timeout -s KILL 45 ./vk-image-memory-probe "$prefix/lib/libvulkan.so" . 4 256 > wrapper-bcn.log 2>&1
result=$?
printf 'wrapper_bcn_exit=%s layer_activation=explicit game_tested=0\n' "$result"
[ "$result" -eq 0 ] || { cat wrapper-bcn.log; exit 1; }
grep -q 'Insert instance layer "VK_LAYER_BCN_BCnLayer"' wrapper-bcn.log || exit 1
grep -q 'wrapper_tested=1 bcn_cases=8' wrapper-bcn.log || exit 1
printf 'wrapper_bcn_run=PASS\n'
