#!/system/bin/sh
set -eu
cd "${1:?test directory required}"
icd=${2:?ICD or loader path required}
label=${3:?fresh label required}
case "$label" in ''|*[!a-zA-Z0-9_-]*) exit 2 ;; esac
[ ! -e "$label" ] || exit 2
mkdir "$label"
export MESA_SHADER_CACHE_DISABLE=true TMPDIR="$PWD/$label" QUASAR_DIAG=0
for format in bc1 bc2 bc3 bc4 bc5 bc7; do
    for variant in tight padded mip; do
        if ps -A -o COMM | grep -Eqi '^[[:space:]]*\[?(Cuphead|gta_sa)(\.exe)?\]?[[:space:]]*$'; then
            echo 'STOP game running'
            exit 2
        fi
        name="$format-$variant"
        cat /sys/kernel/gpu/gpu_info > "$label/$name.gpu-before.txt"
        set +e
        timeout -s KILL 45 ./vk-bcn-pattern-probe "$icd" . "$format" "$variant" > "$label/$name.log" 2>&1
        result=$?
        set -e
        printf '%s exit=%s\n' "$name" "$result" | tee -a "$label/exits.txt"
        cat /sys/kernel/gpu/gpu_info > "$label/$name.gpu-after.txt"
        grep '^bcn_pattern=' "$label/$name.log" || true
        cmp -s "$label/$name.gpu-before.txt" "$label/$name.gpu-after.txt" || { echo 'STOP GPU error counters changed'; exit 1; }
        [ "$result" -eq 0 ] || [ "$result" -eq 1 ] || [ "$result" -eq 3 ] || exit 1
    done
done
