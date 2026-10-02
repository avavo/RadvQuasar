#!/system/bin/sh
# Device-side memory/GPU sampler for the diag3 memory/sync investigation. Driver-independent:
# the same samples are taken with Quasar and with the Samsung driver.
#   sh memsync-sampler-device.sh <out-dir> <duration_s> [interval_s] [process-regex]
# Runs as uid 2000 (adb shell); reads only world/readproc-readable files. One "TICK" line per
# interval with system memory, PSI, zram, sgpu counters, and per matching process: status,
# sgpu per-process BO summary (populated < bytes means GPU memory swapped out by sgpu GMR).
# Every 15th tick it also records `dumpsys meminfo` for the matching processes.
set -u
OUT=${1:?out dir}
DURATION=${2:?duration seconds}
INTERVAL=${3:-1}
MATCH=${4:-'Cuphead\.exe|gta_sa\.exe'}
mkdir -p "$OUT" || exit 1
echo $$ > "$OUT/sampler.pid"
LOG="$OUT/samples.txt"
{
    echo "SAMPLER_BEGIN realtime=$(date +%s.%N) uptime=$(cut -d' ' -f1 /proc/uptime) interval=$INTERVAL duration=$DURATION match=$MATCH"
    echo "MODEL $(getprop ro.product.model) build=$(getprop ro.build.fingerprint)"
    grep -E '^(MemTotal|SwapTotal)' /proc/meminfo | tr -s ' ' | tr '\n' ' '; echo
} >> "$LOG"
end=$(( $(date +%s) + DURATION ))
tick=0
while [ "$(date +%s)" -lt "$end" ]; do
    tick=$((tick + 1))
    now=$(date +%s.%N)
    up=$(cut -d' ' -f1 /proc/uptime)
    mem=$(grep -E '^(MemFree|MemAvailable|Cached|SwapFree|Shmem|Mapped|GpuTotal|ION_heap|KReclaimable):' /proc/meminfo \
          | tr -s ' ' | sed 's/ kB//' | tr '\n' ' ' | sed 's/: /=/g')
    psi=$(head -1 /proc/pressure/memory 2>/dev/null | tr ' ' ',')
    zram=$(cat /sys/block/zram0/mm_stat 2>/dev/null | tr -s ' ' ',')
    gpuinfo=$(cat /sys/kernel/gpu/gpu_info 2>/dev/null | tr -d '"{} ')
    busy=$(cat /sys/kernel/gpu/gpu_busy 2>/dev/null)
    clock=$(cat /sys/kernel/gpu/gpu_clock 2>/dev/null)
    total=$(grep '^total' /sys/kernel/gpu/mem_info 2>/dev/null | tr -s ' ' | cut -d' ' -f2)
    echo "TICK n=$tick realtime=$now uptime=$up $mem psi_mem=$psi zram=$zram gpu_busy=$busy gpu_clock=$clock sgpu_total=$total gpu_info=$gpuinfo" >> "$LOG"
    for pid in $(ps -A -o PID,ARGS | grep -Ei "$MATCH" | grep -v -e grep -e memsync-sampler | awk '{print $1}'); do
        st=$(grep -E '^(Name|VmRSS|VmSize|VmSwap|Threads):' "/proc/$pid/status" 2>/dev/null | tr -s ' \t' ' ' | sed 's/ kB//' \
             | tr '\n' ' ' | sed 's/: /=/g')
        sum=$(cat "/sys/kernel/gpu/proc/$pid/summary" 2>/dev/null)
        gm=$(grep "pid: *$pid " /sys/kernel/gpu/mem_info 2>/dev/null | tr -s ' ' | cut -d' ' -f3)
        oom=$(cat "/proc/$pid/oom_score_adj" 2>/dev/null)
        echo "PROC n=$tick realtime=$now pid=$pid $st oom_adj=$oom sgpu_mem_info=$gm sgpu_summary=[$sum]" >> "$LOG"
        if [ $((tick % 15)) -eq 1 ]; then
            echo "MEMINFO_BEGIN n=$tick realtime=$now pid=$pid" >> "$OUT/meminfo.txt"
            dumpsys meminfo "$pid" 2>/dev/null | head -60 >> "$OUT/meminfo.txt"
            echo "MEMINFO_END pid=$pid" >> "$OUT/meminfo.txt"
        fi
    done
    sleep "$INTERVAL"
done
echo "SAMPLER_END realtime=$(date +%s.%N) ticks=$tick" >> "$LOG"
rm -f "$OUT/sampler.pid"
