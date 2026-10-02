#!/system/bin/sh
set -eu
cd "${1:?test directory required}"
icd=${2:?ICD path or system required}
label=${3:?fresh label required}
case "$label" in ''|*[!a-zA-Z0-9_-]*) exit 2 ;; esac
[ ! -e "$label" ] || exit 2
mkdir "$label"
export MESA_SHADER_CACHE_DISABLE=true QUASAR_DIAG=0 TMPDIR="$PWD/$label"
for test in optimal_rgba optimal_bgra linear_rgba linear_bgra render_sample linear_render shared_mixed; do
    if ps -A -o COMM | grep -Eqi '^[[:space:]]*\[?(Cuphead|gta_sa)(\.exe)?\]?[[:space:]]*$'; then
        echo 'STOP game running'
        exit 2
    fi
    cat /sys/kernel/gpu/gpu_info > "$label/$test.gpu-before.txt"
    set +e
    timeout -s KILL 45 ./vk-image-layout-probe "$icd" . "$test" > "$label/$test.log" 2>&1
    result=$?
    set -e
    printf '%s exit=%s\n' "$test" "$result" | tee -a "$label/exits.txt"
    cat /sys/kernel/gpu/gpu_info > "$label/$test.gpu-after.txt"
    grep -E '^LAYOUT |^GUARDS |^image_layout_probe=|^SKIP |^FAIL ' "$label/$test.log" || true
    if ! cmp -s "$label/$test.gpu-before.txt" "$label/$test.gpu-after.txt"; then
        echo 'STOP GPU error counters changed'
        exit 1
    fi
    [ "$result" -eq 0 ] || [ "$result" -eq 1 ] || [ "$result" -eq 3 ] || exit 1
done
