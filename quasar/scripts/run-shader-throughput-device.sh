#!/system/bin/sh
# Copyright 2026 Quasar. SPDX-License-Identifier: MIT
set -eu
cd "$(dirname "$0")"
policy=${1:?base, delay, ps32 or final2}
id=${2:?unique run id required}
case "$policy" in base|delay|ps32|final2) ;; *) exit 2;; esac
case "$id" in ''|*[!a-zA-Z0-9_-]*) exit 2;; esac
if ps -A -o NAME | grep -Eiq '(wineserver|GhostOfTsushima[.]exe|RE2[.]exe|RDR2[.]exe|Cuphead[.]exe)'; then
    echo 'STOP: game active'; exit 2
fi
out="results-$policy-$id"
[ ! -e "$out" ] || exit 2
mkdir "$out" "$out/pixels"
export LD_LIBRARY_PATH=/data/user/0/com.winlator.vanilla/files/imagefs/usr/lib:/system/lib64
export RADV_XCLIPSE_ADPF=0 QUASAR_DIAG=0 DISABLE_BCN_COMPUTE=1 WRAPPER_EMULATE_BCN=0
export RADV_XCLIPSE_HANG_WA=2 RADV_XCLIPSE_CBFLUSH=meta
export MESA_SHADER_CACHE_DIR="$PWD/shader-cache" MESA_SHADER_CACHE_MAX_SIZE=128MB
export RADV_XCLIPSE_DELAY_ALU=0
unset RADV_PERFTEST
driver=vulkan.quasar.so
case "$policy" in delay) export RADV_XCLIPSE_DELAY_ALU=1;; ps32) export RADV_PERFTEST=pswave32;; final2) unset RADV_XCLIPSE_DELAY_ALU; driver=vulkan.final2.so;; esac
sha256sum "$driver" vk-shader-throughput-bench ./*.spv > "$out/inputs.sha256"
cat /sys/kernel/gpu/gpu_info > "$out/gpu.before"
cat /sys/kernel/gpu/gpu_clock > "$out/clock.before"
date +%s > "$out/epoch"
code=0
timeout -s KILL 90 ./vk-shader-throughput-bench "$PWD/$driver" . "$out/pixels" > "$out/bench.log" 2>&1 || code=$?
echo "$code" > "$out/exit"
cat /sys/kernel/gpu/gpu_clock > "$out/clock.after"
cat /sys/kernel/gpu/gpu_info > "$out/gpu.after"
grep -E '^shader_bench|shader_throughput_probe=|FAIL|TIMEOUT' "$out/bench.log" || true
cmp -s "$out/gpu.before" "$out/gpu.after" || { echo 'STOP: GPU fault counters changed'; exit 1; }
[ "$code" = 0 ] || { tail -n 10 "$out/bench.log"; exit "$code"; }
echo "shader_candidate_run=DONE policy=$policy pixel_comparison=pending"
