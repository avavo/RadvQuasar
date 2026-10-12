#!/system/bin/sh
set -eu
base=/data/user/0/com.winlator.vanilla
prefix=$base/files/imagefs/usr
hooks=/data/app/~~cmgIoXwaYBenpSSQiCxLPg==/com.winlator.vanilla-BYWT9u4s1UPO8xqiTbfn6g==/lib/arm64
task=$base/cache/quasar-re2-r8-assets
out=$1
guard() {
    if ps -A | grep -Eiq 're2.exe|Cuphead|GTAIV|GTA5|RDR2|wineserver'; then exit 2; fi
}
guard
[ ! -e "$out" ]
mkdir "$out"
mkdir -p "$task/assets"
cp /data/local/tmp/quasar-re2-assets/* "$task/assets/"
cp /data/local/tmp/quasar-re2-asset-probe "$task/vk-asset-probe"
cp "$base/cache/quasar-re2-r7-material/"*.spv "$task/"
cp /data/local/tmp/quasar-re2-r8-vulkan.so "$task/vulkan.quasar.so"
chmod 755 "$task/vk-asset-probe"
cd "$task"
export LD_LIBRARY_PATH="$prefix/lib:$hooks" LD_PRELOAD=/system/lib64/libcrypto.so
export VK_ICD_FILENAMES="$prefix/share/vulkan/icd.d/wrapper_icd.aarch64.json"
export DISABLE_BCN_COMPUTE=1 WRAPPER_EMULATE_BCN=0
export RADV_XCLIPSE_HANG_WA=1 RADV_XCLIPSE_ADPF=0
export MESA_SHADER_CACHE_DIR="$task/shader-cache" MESA_SHADER_CACHE_MAX_SIZE=32MB
export ADRENOTOOLS_DRIVER_PATH="$task/" ADRENOTOOLS_DRIVER_NAME=vulkan.quasar.so ADRENOTOOLS_HOOKS_PATH="$hooks"
unset BCN_UNCOMPRESSED_CONTROL BCN_INPUT_PIXELS BCN_REFERENCE_DIR RADV_XCLIPSE_BC7_ASTC RADV_XCLIPSE_BC_TRANSCODE_ASTC RADV_TEX_ANISO
while read -r tag format size filename; do
    case "$format" in bc7|bc7s) ;; *) continue ;; esac
    guard
    mkdir "$out/astc-$tag"
    export TMPDIR="$out/astc-$tag" BCN_ASSET_SIZE="$size" BCN_INPUT_BLOCKS="$task/assets/$filename"
    cat /sys/kernel/gpu/gpu_info > "$TMPDIR/before"
    result=0
    timeout -s KILL 45 ./vk-asset-probe "loader:$prefix/lib/libvulkan.so" . "$format" tight core > "$TMPDIR/probe.log" 2>&1 || result=$?
    cat /sys/kernel/gpu/gpu_info > "$TMPDIR/after"
    cmp "$TMPDIR/before" "$TMPDIR/after"
    [ "$result" -le 1 ]
    grep -q '^bcn_queries=PASS' "$TMPDIR/probe.log"
    grep -q 'guard_violations=0' "$TMPDIR/probe.log"
    echo "asset_case=$tag captured=1"
done < "$task/assets/cases.tsv"
sha256sum "$task/vulkan.quasar.so"
echo asset_controls=COMPLETE
