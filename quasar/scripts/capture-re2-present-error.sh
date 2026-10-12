#!/system/bin/sh
set -eu
out=$1
mkdir -p "$out"
date -Iseconds > "$out/time.txt"
ps -A -o PID,PPID,NAME,ARGS > "$out/processes.txt"
cat /proc/meminfo > "$out/meminfo.txt"
cat /sys/kernel/gpu/mem_info > "$out/gpu-memory.txt" 2>/dev/null || true
cat /sys/kernel/gpu/gpu_info > "$out/gpu-counters.txt" 2>/dev/null || true
for pid in $(ps -A -o PID,ARGS | awk '/[rR][eE]2.exe/ && !/awk/ {print $1}'); do
    [ -r "/proc/$pid/maps" ] || continue
    cat "/proc/$pid/status" > "$out/$pid-status.txt"
    cat "/proc/$pid/smaps_rollup" > "$out/$pid-smaps.txt" 2>/dev/null || true
    grep -E 'vulkan|bcn_layer|FEXCore|FEXLoader' "/proc/$pid/maps" > "$out/$pid-drivers.txt" || true
    tr '\000' '\n' < "/proc/$pid/environ" | grep -E '^(RADV_|WRAPPER_|DISABLE_BCN|ENABLE_BCN|FEX_.*TSO|MESA_.*CACHE|VKD3D_|DXVK_)' > "$out/$pid-env.txt" || true
done
for log in /sdcard/Download/quasar-re2-*.log /sdcard/Download/quasar-re2-dx11-runtime/re2*.log; do
    [ -f "$log" ] || continue
    cp "$log" "$out/$(basename "$log")"
done
echo 'capture=COMPLETE read_only=1 game_closed=0 cache_cleared=0'
