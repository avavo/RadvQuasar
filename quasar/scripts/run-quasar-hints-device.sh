#!/system/bin/sh
set -eu
cd "$(dirname "$0")"
chmod 755 ./vk-quasar-hints-probe
out=${1:?fresh output name}
case "$out" in *[!A-Za-z0-9_-]*|'') exit 2;; esac
if ps -A -o NAME | grep -Eiq '(^|[ /])(eden|yuzu|citron|winlator|wine|RE2([.]exe)?|Cuphead([.]exe)?|gta_sa|GTAIV|GTA5|RDR2)($|[ /.])'; then
    echo 'REFUSED: a game/emulator is running; GPU probe was not started' >&2
    exit 2
fi
[ ! -e "$out" ] || exit 2
[ -r /sys/kernel/gpu/gpu_info ] || exit 2
mkdir "$out"
for mode in absent api gpu; do
    cat /sys/kernel/gpu/gpu_info > "$out/$mode.before.json"
    result=0
    timeout -s KILL 25 ./vk-quasar-hints-probe "$PWD/vulkan.quasar.so" "$mode" > "$out/$mode.log" 2>&1 || result=$?
    echo "$result" > "$out/$mode.exit-code"
    cat /sys/kernel/gpu/gpu_info > "$out/$mode.after.json"
    cat "$out/$mode.log"
    if ! cmp -s "$out/$mode.before.json" "$out/$mode.after.json"; then
        echo 'STOP: GPU error counters changed' >&2
        exit 2
    fi
    [ "$result" = 0 ] || exit "$result"
    grep -q '^quasar_hints_probe=PASS' "$out/$mode.log" || exit 1
done
echo 'quasar_hints_device=PASS modes=absent,api,gpu counters=stable'
