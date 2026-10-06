#!/system/bin/sh
set -eu
cd "${1:?private test directory}"
driver=${2:?baseline.so, named.so or stock}
label=${3:?fresh output directory}
format=${4:-bc3}
variant=${5:-tight}
api=${6:-core}
case "$driver" in baseline.so|named.so|upload.so|upload2.so|draw1.so|stock) ;; *) exit 2 ;; esac
case "$format" in bc1rgb|bc1rgbs|bc1|bc1s|bc2|bc2s|bc3|bc3s) ;; *) exit 2 ;; esac
case "$variant" in tight|padded|mip|cuphead) ;; *) exit 2 ;; esac
case "$label" in ''|*[!a-zA-Z0-9_-]*) exit 2 ;; esac
case "$api" in legacy|core) ;; *) echo 'STOP unsupported alias for this A/B'; exit 2 ;; esac
if ps -A | grep -i '[C]uphead.exe' >/dev/null; then echo 'STOP game still present'; exit 2; fi
prefix=${PREFIX:?imagefs usr required}
hooks=${NATIVE_LIBRARY_DIR:?native hooks directory required}
mkdir "$label"
export LD_LIBRARY_PATH="$PWD/layer:$prefix/lib:$hooks" LD_PRELOAD=/system/lib64/libcrypto.so
export VK_ICD_FILENAMES="$prefix/share/vulkan/icd.d/wrapper_icd.aarch64.json"
export VK_LAYER_PATH="$PWD/layer" VK_IMPLICIT_LAYER_PATH="$PWD/empty-implicit"
export VK_INSTANCE_LAYERS=VK_LAYER_BCN_BCnLayer VK_LOADER_DEBUG=layer
export ENABLE_BCN_COMPUTE=1 BCN_COMPUTE_AUTO=1
export WRAPPER_EMULATE_BCN=3 WRAPPER_USE_BCN_CACHE=1 WRAPPER_RESOURCE_TYPE=auto
export MESA_SHADER_CACHE_DISABLE=true QUASAR_DIAG=0 RADV_XCLIPSE_ADPF=0
export RADV_XCLIPSE_DRIVER_ID=samsung
unset ADRENOTOOLS_DRIVER_PATH ADRENOTOOLS_DRIVER_NAME ADRENOTOOLS_HOOKS_PATH
if [ "$driver" != stock ]; then
    export ADRENOTOOLS_DRIVER_PATH="$PWD/" ADRENOTOOLS_DRIVER_NAME="$driver" ADRENOTOOLS_HOOKS_PATH="$hooks"
fi
export TMPDIR="$PWD/$label"
cat /sys/kernel/gpu/gpu_info > "$label/gpu-before.txt"
set +e
timeout -s KILL 30 ./vk-bcn-pattern-probe "loader:$prefix/lib/libvulkan.so" . "$format" "$variant" "$api" > "$label/probe.log" 2>&1
result=$?
set -e
cat /sys/kernel/gpu/gpu_info > "$label/gpu-after.txt"
grep -E 'driverID=|^device:|^bcn_|^BCN_|^GPU:|^bcn_pattern' "$label/probe.log" || true
if ! cmp -s "$label/gpu-before.txt" "$label/gpu-after.txt"; then
    echo "cuphead_name_ab=STOP counters_changed=1 label=$label exit=$result"
    exit 4
fi
echo "cuphead_name_ab=COMPLETE counters_changed=0 label=$label exit=$result"
exit "$result"
