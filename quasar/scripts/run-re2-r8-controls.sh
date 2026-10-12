#!/system/bin/sh
set -eu
base=/data/user/0/com.winlator.vanilla
prefix=$base/files/imagefs/usr
hooks=/data/app/~~cmgIoXwaYBenpSSQiCxLPg==/com.winlator.vanilla-BYWT9u4s1UPO8xqiTbfn6g==/lib/arm64
task=$base/cache/quasar-re2-r8-controls
out=$1
guard() { if ps -A | grep -Eiq 're2.exe|Cuphead|GTAIV|GTA5|RDR2|wineserver'; then exit 2; fi; }
guard
[ ! -e "$out" ]
mkdir -p "$task" "$out"
cp /data/local/tmp/quasar-re2-r8-vulkan.so "$task/vulkan.quasar.so"
cp /data/local/tmp/quasar-re2-r8-bench-probe "$task/vk-bcn-pattern-probe"
cp "$base/cache/quasar-re2-r7-controls/vk-image-requirements-probe" "$task/"
cp "$base/cache/quasar-re2-r7-material/"*.spv "$task/"
chmod 755 "$task/vk-bcn-pattern-probe" "$task/vk-image-requirements-probe"
cd "$task"
export LD_LIBRARY_PATH="$prefix/lib:$hooks" LD_PRELOAD=/system/lib64/libcrypto.so
export VK_ICD_FILENAMES="$prefix/share/vulkan/icd.d/wrapper_icd.aarch64.json"
export DISABLE_BCN_COMPUTE=1 WRAPPER_EMULATE_BCN=0
export ADRENOTOOLS_DRIVER_PATH="$task/" ADRENOTOOLS_DRIVER_NAME=vulkan.quasar.so ADRENOTOOLS_HOOKS_PATH="$hooks"
export RADV_XCLIPSE_HANG_WA=1 RADV_XCLIPSE_ADPF=0
export MESA_SHADER_CACHE_DIR="$task/shader-cache" MESA_SHADER_CACHE_MAX_SIZE=32MB
unset BCN_INPUT_BLOCKS BCN_ASSET_SIZE BCN_REFERENCE_DIR BCN_BENCH_BLOCKS RADV_XCLIPSE_BC7_ASTC RADV_XCLIPSE_BC_TRANSCODE_ASTC RADV_XCLIPSE_DRIVER_ID
run_case() {
    format=$1 variant=$2 api=$3
    guard
    label=$profile-$api-$format-$variant
    mkdir "$out/$label"
    export TMPDIR="$out/$label"
    cat /sys/kernel/gpu/gpu_info > "$TMPDIR/before"
    result=0
    timeout -s KILL 45 ./vk-bcn-pattern-probe "loader:$prefix/lib/libvulkan.so" . "$format" "$variant" "$api" > "$TMPDIR/probe.log" 2>&1 || result=$?
    cat /sys/kernel/gpu/gpu_info > "$TMPDIR/after"
    cmp "$TMPDIR/before" "$TMPDIR/after"
    [ "$result" -le 1 ]
    grep -q '^bcn_queries=PASS' "$TMPDIR/probe.log"
    grep -q 'guard_violations=0' "$TMPDIR/probe.log"
    if [ "$profile" = fallback ] || [ "$profile" = native ]; then grep -q '^bcn_pattern=PASS' "$TMPDIR/probe.log"; fi
    echo "control=$label captured=1"
}
if [ "${2:-all}" = bc5alias ]; then
    profile=astc
    export ADRENOTOOLS_DRIVER_PATH="$base/files/contents/adrenotools/reengine fix r7/"
    run_case bc5 viewalias core
    echo baseline_bc5_alias=CAPTURED
    exit 0
fi
if [ "${2:-all}" = all ]; then
profile=astc
for format in bc5 bc7 bc7s; do
    for variant in tight padded mip array swizzle imagecopy blockcopy tiny multiregion mipbatch; do run_case "$format" "$variant" core; done
    if [ "$format" != bc5 ]; then run_case "$format" viewalias core; fi
    run_case "$format" padded khr
    run_case "$format" padded legacy
done
profile=fallback
export RADV_XCLIPSE_BC_TRANSCODE_ASTC=0
for format in bc4 bc5 bc7 bc7s; do run_case "$format" padded core; done
for format in bc4sn bc5sn bc6u bc6s; do run_case "$format" float core; done
unset RADV_XCLIPSE_BC_TRANSCODE_ASTC
fi
profile=stock
unset ADRENOTOOLS_DRIVER_PATH ADRENOTOOLS_DRIVER_NAME ADRENOTOOLS_HOOKS_PATH
for format in bc1 bc2 bc3 bc1s bc2s bc3s; do run_case "$format" tight core; done
export ADRENOTOOLS_DRIVER_PATH="$task/" ADRENOTOOLS_DRIVER_NAME=vulkan.quasar.so ADRENOTOOLS_HOOKS_PATH="$hooks"
profile=native
for format in bc1 bc2 bc3 bc1s bc2s bc3s; do
    export BCN_REFERENCE_DIR="$out/stock-core-$format-tight"
    run_case "$format" tight core
done
unset BCN_REFERENCE_DIR
mkdir "$out/requirements"
guard
timeout -s KILL 45 ./vk-image-requirements-probe "loader:$prefix/lib/libvulkan.so" > "$out/requirements/probe.log" 2>&1
sha256sum "$task/vulkan.quasar.so"
echo controls=COMPLETE
