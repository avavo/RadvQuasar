#!/system/bin/sh
set -eu
cd "$(dirname "$0")"
out=${1:?new output label}; shift
labels=${*:-perf-restored extensions3}
case "$out" in *[!A-Za-z0-9_-]*|'') exit 2;; esac
[ ! -e "$out" ] || exit 2
mkdir "$out"
for label in $labels; do
    mkdir "$out/$label"
    for scene in $(./vkscenes list); do
        if ps -A | grep -Eiq 'Cuphead|gta_sa|GTAIV|GTA5|RDR2'; then
            echo 'REFUSED: close games before GPU regression' >&2
            exit 2
        fi
        cat /sys/kernel/gpu/gpu_info > "$out/$label/$scene.before.json"
        result=0
        RADV_XCLIPSE_ADPF=0 timeout -s KILL 45 ./vkscenes "$PWD/$label.so" ./spv "$out/$label" "$scene" > "$out/$label/$scene.log" 2>&1 || result=$?
        cat /sys/kernel/gpu/gpu_info > "$out/$label/$scene.after.json"
        if ! cmp -s "$out/$label/$scene.before.json" "$out/$label/$scene.after.json"; then
            echo "STOP: GPU counters changed $label/$scene" >&2
            exit 2
        fi
        [ "$result" = 0 ] || [ "$result" = 3 ] || exit "$result"
        grep -Eq "^SCENE $scene status=(DONE|SKIP)" "$out/$label/$scene.log" || exit 1
        printf '%s %s exit=%s gpu_counters=unchanged\n' "$label" "$scene" "$result"
    done
done
