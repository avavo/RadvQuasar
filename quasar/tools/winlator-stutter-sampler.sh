#!/system/bin/sh
# passive sampler: per-thread stat of the Winlator uid, GPU/CPU clocks, vmstat, input file size
label=${1:?label}; dur=${2:-900}
out=/sdcard/Download/quasar-input-stutter-$label
root=/data/user/0/com.winlator.vanilla/files
mkdir -p "$out"
uid=$(stat -c %u "$root")
up0=$(cut -d" " -f22 /proc/self/stat)
echo "start uptime=$up0 realtime=$(date +%s.%N) uid=$uid" > "$out/clock.txt"
maxn=$((dur * 4))
n=0; globs=""
while :; do

  [ "$n" -ge "$maxn" ] && break
  [ -f "$out/STOP" ] && break
  if [ $((n % 8)) -eq 0 ]; then
    globs=""
    for p in $(ps -A -o PID,UID | awk -v u="$uid" '$2==u{print $1}'); do globs="$globs /proc/$p/task/*/stat"; done
  fi
  {
    echo T
    echo "S $(stat -c %s $root/imagefs/dev/input/event0 2>/dev/null)"
    echo "G $(cat /sys/kernel/gpu/gpu_governor 2>/dev/null)"
    cat /proc/self/stat /sys/kernel/gpu/gpu_busy /sys/kernel/gpu/gpu_clock /sys/kernel/gpu/gpu_max_clock /sys/devices/system/cpu/cpufreq/policy*/scaling_cur_freq /sys/devices/system/cpu/cpufreq/policy*/scaling_max_freq /proc/vmstat /proc/meminfo $globs 2>/dev/null | grep -vE '^(nr_|numa|pgalloc|pgskip|pgsteal|pgscan|pgrefill|pgdemote|pgpromote|thp|compact|balloon|htlb|unevictable|workingset|kswapd|drop|allocstall|pgmigrate|swap_ra|direct|zone|slabs|pgdeactivate|pgactivate|pglazy|pgrotated|pgfree|pgreuse|pgpgin|pgpgout|pgfault |pginode|pageoutrun|Hugepage|HugePages|Hugetlb|DirectMap|Vmalloc|Commit|Bounce|Writeback|NFS|Shmem|KReclaimable|SReclaimable|SUnreclaim|KernelStack|PageTables|SecPageTables|Percpu|Mlocked|Unevictable|Active|Inactive|Mapped|AnonPages|Dirty|Buffers|Cached|SwapCached|MemTotal|MemFree|Zswap|FileHuge|FilePmd|ShmemHuge|ShmemPmd|CmaTotal|CmaFree|Unaccepted)'
  } >> "$out/samples.txt"
  n=$((n + 1))
  sleep 0.25
done
up=$(cut -d" " -f22 /proc/self/stat)
echo "end uptime=$up realtime=$(date +%s.%N)" >> "$out/clock.txt"
cp $root/imagefs/dev/input/event0 "$out/event0.bin" 2>/dev/null
echo done > "$out/DONE"
