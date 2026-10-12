#!/system/bin/sh
set -eu
base=/data/user/0/com.winlator.vanilla
prefix=$base/files/imagefs/usr
hooks=/data/app/~~cmgIoXwaYBenpSSQiCxLPg==/com.winlator.vanilla-BYWT9u4s1UPO8xqiTbfn6g==/lib/arm64
task=$base/cache/quasar-re2-r8-assets
out=$1
if ps -A | grep -Eiq 're2.exe|Cuphead|GTAIV|GTA5|RDR2|wineserver'; then exit 2; fi
[ ! -e "$out" ]
mkdir "$out"
cp /data/local/tmp/quasar-re2-r8-bench-probe "$task/vk-bench-probe"
chmod 755 "$task/vk-bench-probe"
cd "$task"
export LD_LIBRARY_PATH="$prefix/lib:$hooks" LD_PRELOAD=/system/lib64/libcrypto.so
export VK_ICD_FILENAMES="$prefix/share/vulkan/icd.d/wrapper_icd.aarch64.json"
export DISABLE_BCN_COMPUTE=1 WRAPPER_EMULATE_BCN=0
export RADV_XCLIPSE_HANG_WA=1 RADV_XCLIPSE_ADPF=0
export MESA_SHADER_CACHE_DIR="$task/shader-cache" MESA_SHADER_CACHE_MAX_SIZE=32MB
export ADRENOTOOLS_HOOKS_PATH="$hooks"
unset BCN_INPUT_BLOCKS BCN_ASSET_SIZE BCN_REFERENCE_DIR RADV_XCLIPSE_BC7_ASTC RADV_XCLIPSE_BC_TRANSCODE_ASTC BCN_BENCH_BLOCKS
for sample in synthetic stream-pl0070_hair_nrmr-mip0 stream-pl0005_body_nrmr-mip0 stream-sm10_001_indoorplant01a_a_nrmr-mip0; do
    unset BCN_BENCH_BLOCKS
    if [ "$sample" != synthetic ]; then export BCN_BENCH_BLOCKS="$task/assets/$sample.blocks"; fi
for run in 1 2 3; do
    for version in r7 r8; do
        if [ "$version" = r7 ]; then
            export ADRENOTOOLS_DRIVER_PATH="$base/files/contents/adrenotools/reengine fix r7/"
        else
            export ADRENOTOOLS_DRIVER_PATH="$task/"
        fi
        export ADRENOTOOLS_DRIVER_NAME=vulkan.quasar.so
        if ps -A | grep -Eiq 're2.exe|Cuphead|GTAIV|GTA5|RDR2|wineserver'; then exit 2; fi
        export TMPDIR="$out/$sample-$version-$run"
        mkdir "$TMPDIR"
        cat /sys/kernel/gpu/gpu_info > "$TMPDIR/before"
        result=0
        timeout -s KILL 45 ./vk-bench-probe "loader:$prefix/lib/libvulkan.so" . bc7 bench core > "$TMPDIR/probe.log" 2>&1 || result=$?
        cat /sys/kernel/gpu/gpu_info > "$TMPDIR/after"
        cmp "$TMPDIR/before" "$TMPDIR/after"
        [ "$result" -le 1 ]
        grep -q 'guard_violations=0' "$TMPDIR/probe.log"
        grep -E '^bcn_cold_upload|^bcn_bench=' "$TMPDIR/probe.log"
    done
done
done
echo bench=COMPLETE
