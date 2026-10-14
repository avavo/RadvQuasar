#!/system/bin/sh
# Copyright 2026 Quasar. SPDX-License-Identifier: MIT
# Tests only staged binaries. Does not replace the driver or change DVFS.
set -eu
cd "$(dirname "$0")"
policy=${1:?all1, meta1, meta2, release or release2}
suite=${2:?bench, sync, image, geo, api, formats, wrapper-bench or stress}
run_id=${3:-}
case "$run_id" in *[!a-zA-Z0-9_-]*) exit 2;; esac
case "$policy" in all1|meta1|meta2|release|release2|parent3|release4) ;; *) exit 2;; esac
case "$suite" in bench|sync|image|geo|api|formats|bcn|bc5|bc7|wrapper-bench|stress) ;; *) exit 2;; esac
if ps -A -o NAME | grep -Eiq '(wineserver|GhostOfTsushima[.]exe|RE2[.]exe|RDR2[.]exe|Cuphead[.]exe)'; then
    echo 'STOP: game active'; exit 2
fi
out="results-$policy-$suite"
[ -z "$run_id" ] || out="$out-$run_id"
[ ! -e "$out" ] || { echo 'STOP: results exist'; exit 2; }
mkdir "$out"
prefix=/data/user/0/com.winlator.vanilla/files/imagefs/usr
export LD_LIBRARY_PATH="$prefix/lib:/system/lib64"
export MESA_SHADER_CACHE_DIR="$PWD/shader-cache" MESA_SHADER_CACHE_MAX_SIZE=64MB
export RADV_XCLIPSE_ADPF=0 QUASAR_DIAG=0 DISABLE_BCN_COMPUTE=1 WRAPPER_EMULATE_BCN=0
export QUASAR_BARRIER_SECONDS=8 QUASAR_PROBE_BCN=1
limit=35
if [ "$suite" = stress ]; then
    export QUASAR_BARRIER_SECONDS=120
    limit=145
fi
unset RADV_XCLIPSE_HANG_WA RADV_XCLIPSE_CBFLUSH RADV_XCLIPSE_CBFLUSH_SKIP
driver="$PWD/vulkan.baseline.so"
case "$policy" in
    all1) export RADV_XCLIPSE_HANG_WA=1 RADV_XCLIPSE_CBFLUSH=all;;
    meta1) export RADV_XCLIPSE_HANG_WA=1 RADV_XCLIPSE_CBFLUSH=meta;;
    meta2) export RADV_XCLIPSE_HANG_WA=2 RADV_XCLIPSE_CBFLUSH=meta;;
    release) driver="$PWD/vulkan.optimized.so";;
    release2) driver="$PWD/vulkan.optimized2.so";;
    parent3) driver="$PWD/vulkan.parent3.so";;
    release4) driver="$PWD/vulkan.optimized4.so";;
esac
sha256sum "$driver" > "$out/driver.sha256"
target="$driver"
if [ "$suite" = wrapper-bench ]; then
    hooks=${4:?Android app native arm64 library directory required}
    export LD_LIBRARY_PATH="$prefix/lib:$hooks:/system/lib64"
    export LD_PRELOAD=/system/lib64/libcrypto.so
    export VK_ICD_FILENAMES="$prefix/share/vulkan/icd.d/wrapper_icd.aarch64.json"
    export ADRENOTOOLS_DRIVER_PATH="$PWD/" ADRENOTOOLS_DRIVER_NAME="${driver##*/}" ADRENOTOOLS_HOOKS_PATH="$hooks"
    export WRAPPER_ASTC_8x8=0
    target="loader:$prefix/lib/libvulkan.so"
    sha256sum "$prefix/lib/libvulkan_wrapper.so" > "$out/wrapper.sha256"
fi
run() {
    name=$1; shift
    cat /sys/kernel/gpu/gpu_info > "$out/$name.before"
    date +%s > "$out/$name.time"
    cat /sys/kernel/gpu/gpu_clock > "$out/$name.clock-before"
    code=0
    timeout -s KILL "$limit" "$@" > "$out/$name.log" 2>&1 || code=$?
    echo "$code" > "$out/$name.exit"
    cat /sys/kernel/gpu/gpu_clock > "$out/$name.clock-after"
    cat /sys/kernel/gpu/gpu_info > "$out/$name.after"
    grep -E 'draw_bench=|draw_throughput_probe=|RESULT |geom_probe case=|image_memory_probe=|quasar_hints_probe=|FAIL |TIMEOUT|guard_violations=' "$out/$name.log" | tail -n 15 || true
    if ! cmp -s "$out/$name.before" "$out/$name.after"; then
        echo "STOP: GPU counters changed: $name"; exit 1
    fi
    [ "$code" = 0 ] || { tail -n 12 "$out/$name.log"; exit "$code"; }
}
case "$suite" in
    bench) run bench ./vk-draw-throughput-bench "$driver" .;;
    wrapper-bench) run bench ./vk-draw-throughput-bench "$target" .;;
    sync)
        run copy-barrier ./vk-geom-probe "$driver" . copy_barrier
        run dispatch-chain ./vk-geom-probe "$driver" . dispatch_chain
        run host-stream ./vk-geom-probe "$driver" . host_stream;;
    image) run images ./vk-image-memory-probe "$driver" . 2 32;;
    geo)
        for testcase in gs_streams gs_render tess_render fs_scratch; do
            run "$testcase" ./vk-geom-probe "$driver" . "$testcase"
        done
        if [ "$policy" = release2 ] || [ "$policy" = release4 ]; then
            run compute-scratch ./vk-geom-probe "$driver" . scratch_waves
        fi;;
    api) run api ./vk-quasar-hints-probe "$driver" api;;
    formats)
        run rgb8 ./vk-rgb8-probe "$driver" . rgb8
        run format-ops ./vk-rgb8-probe "$driver" . ops
        mkdir "$out/video-output"
        run p010-ahb ./video-probe "$driver" . ahb "$out/video-output";;
    bcn)
        run bc5-draw ./vk-bcn-pattern-probe "$driver" . bc5 drawbench
        run bc7-draw ./vk-bcn-pattern-probe "$driver" . bc7 drawbench;;
    bc5|bc7)
        export BCN_BENCH_PIXELS="$out/pixels.rgba"
        run "$suite-draw" ./vk-bcn-pattern-probe "$driver" . "$suite" drawbench;;
    stress) run color-depth-barriers ./vk-geom-probe "$driver" . copy_barrier;;
esac
echo "gpu_throughput_suite=PASS policy=$policy suite=$suite counters=stable"
