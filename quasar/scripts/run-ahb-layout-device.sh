#!/system/bin/sh
set -eu
cd "${1:?test directory required}"
icd=${2:?ICD path or system required}
label=${3:?fresh label required}
case "$label" in ''|*[!a-zA-Z0-9_-]*) exit 2 ;; esac
[ ! -e "$label" ] || exit 2
mkdir "$label"
export MESA_SHADER_CACHE_DISABLE=true QUASAR_DIAG=0 TMPDIR="$PWD/$label"
probe=/data/local/tmp/quasar-gta-0018-20261001/ahb-probe
for size in 257x129 640x480 1280x720 1920x1080; do
    if ps -A -o COMM | grep -Eqi '^[[:space:]]*\[?(Cuphead|gta_sa)(\.exe)?\]?[[:space:]]*$'; then
        echo 'STOP game running'
        exit 2
    fi
    cat /sys/kernel/gpu/gpu_info > "$label/$size.gpu-before.txt"
    set +e
    if [ "$icd" = system ]; then
        timeout -s KILL 30 "$probe" --system --only t3,t4 --w "${size%x*}" --h "${size#*x}" --frames 3 > "$label/$size.log" 2>&1
    else
        timeout -s KILL 30 "$probe" --lib "$icd" --only t3,t4 --w "${size%x*}" --h "${size#*x}" --frames 3 > "$label/$size.log" 2>&1
    fi
    result=$?
    set -e
    printf '%s exit=%s\n' "$size" "$result" | tee -a "$label/exits.txt"
    cat /sys/kernel/gpu/gpu_info > "$label/$size.gpu-after.txt"
    grep -E 'PASS|FAIL|RESUMEN|AHB: stride|rowPitch' "$label/$size.log" || true
    cmp -s "$label/$size.gpu-before.txt" "$label/$size.gpu-after.txt" || { echo 'STOP GPU error counters changed'; exit 1; }
    [ "$result" -eq 0 ] || exit 1
done
