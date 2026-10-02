#!/system/bin/sh
set -eu
cd "${1:?test directory required}"
icd=${2:?ICD path or system required}
label=${3:?fresh label required}
case "$label" in ''|*[!a-zA-Z0-9_-]*) exit 2 ;; esac
[ ! -e "$label" ] || exit 2
mkdir "$label"
export MESA_SHADER_CACHE_DISABLE=true QUASAR_DIAG=${QUASAR_DIAG:-0} TMPDIR="$PWD/$label"
for input in static library dynamic; do
    for alignment in aligned unaligned; do
        if ps -A -o COMM | grep -Eqi '^[[:space:]]*\[?(Cuphead|gta_sa)(\.exe)?\]?[[:space:]]*$'; then
            echo 'STOP game running'
            exit 2
        fi
        name="$input-$alignment"
        cat /sys/kernel/gpu/gpu_info > "$label/$name.gpu-before.txt"
        set +e
        timeout -s KILL 45 ./vk-vertex-stall-probe "$icd" . "$input" "$alignment" > "$label/$name.log" 2>&1
        result=$?
        set -e
        printf '%s exit=%s\n' "$name" "$result" | tee -a "$label/exits.txt"
        cat /sys/kernel/gpu/gpu_info > "$label/$name.gpu-after.txt"
        grep -E '^vertex_stall=|^FAIL' "$label/$name.log" || true
        cmp -s "$label/$name.gpu-before.txt" "$label/$name.gpu-after.txt" || { echo 'STOP GPU error counters changed'; exit 1; }
        [ "$result" -eq 0 ] || exit 1
    done
done
