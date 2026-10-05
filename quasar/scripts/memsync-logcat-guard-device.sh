#!/system/bin/sh
capture_dir=$1
sampler_pid=$2
case "$capture_dir" in
  /data/local/tmp/memsync-*) ;;
  *) exit 2 ;;
esac
case "$sampler_pid" in
  ''|*[!0-9]*) exit 2 ;;
esac

ticks=0
while [ "$ticks" -lt 480 ]; do
  command=$(tr '\000' ' ' < "/proc/$sampler_pid/cmdline" 2>/dev/null)
  case "$command" in
    *memsync-sampler-device.sh*"$capture_dir"*) ;;
    *) break ;;
  esac
  sleep 5
  ticks=$((ticks + 1))
done

for proc in /proc/[0-9]*/cmdline; do
  command=$(tr '\000' ' ' < "$proc" 2>/dev/null)
  case "$command" in
    "logcat "*"$capture_dir/"*)
      logger_pid=${proc#/proc/}
      logger_pid=${logger_pid%/cmdline}
      kill "$logger_pid" 2>/dev/null
      ;;
  esac
done
