#!/system/bin/sh
# Discovery only, using the installed Wine/Wrapper and the launcher's driver/layers.
set -eu
task=/data/user/0/com.winlator.vanilla/cache/quasar4-wrapper-enum-20261012
export QUASAR_PROBE_MODE=enum QUASAR_PROBE_LOG='C:\windows\temp\quasar4-installed-enum.calls.log'
export WINEDEBUG=+err,+warn,+vulkan
# No opt-in override: verify the installed Wrapper's default experimental gate.
unset RADV_QUASAR_EXPERIMENTAL_EXTENSIONS
wine=/data/user/0/com.winlator.vanilla/files/contents/Wine/10-arm64ec-0/bin/wine
result=0
timeout -s KILL 35 "$wine" "$task/vk-quasar-hints-probe.exe" > "$task/installed-enum.log" 2>&1 || result=$?
echo "$result" > "$task/installed-enum.exit-code"
cp /data/user/0/com.winlator.vanilla/files/imagefs/home/xuser-1/.wine/drive_c/windows/temp/quasar4-installed-enum.calls.log "$task/installed-enum.calls.log"
cat "$task/installed-enum.calls.log"
"/data/user/0/com.winlator.vanilla/files/contents/Wine/10-arm64ec-0/bin/wineserver" -k
exit "$result"
