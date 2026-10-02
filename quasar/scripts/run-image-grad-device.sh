#!/system/bin/sh
set -eu
cd "${1:?test directory required}"
ICD=${2:?ICD path or system required}
LABEL=${3:?unique label required}
ROUNDS=${4:-1}
RESIDENT=${5:-0}
case "$LABEL" in ''|*[!a-zA-Z0-9_-]*) exit 2 ;; esac
[ ! -e "$LABEL" ] || exit 2
mkdir "$LABEL"
export MESA_SHADER_CACHE_DISABLE=true
export QUASAR_DIAG=0
export TMPDIR="$PWD/$LABEL"
for shader in tex.frag tex-grad.frag tex-grad-offset.frag; do
    if ps -A -o COMM | grep -Eqi '^[[:space:]]*\[?(Cuphead|gta_sa)(\.exe)?\]?[[:space:]]*$'; then
        echo 'STOP game running'
        exit 2
    fi
    cat /sys/kernel/gpu/gpu_info > "$LABEL/$shader.gpu-before.txt"
    set +e
    timeout -s KILL 45 ./vk-image-memory-probe "$ICD" . "$ROUNDS" "$RESIDENT" "$shader" \
        > "$LABEL/$shader.log" 2>&1
    result=$?
    set -e
    printf '%s exit=%s\n' "$shader" "$result" | tee -a "$LABEL/exits.txt"
    cat /sys/kernel/gpu/gpu_info > "$LABEL/$shader.gpu-after.txt"
    grep -E '^IMAGE |^image_memory_probe=|^FAIL ' "$LABEL/$shader.log" || true
    if ! cmp -s "$LABEL/$shader.gpu-before.txt" "$LABEL/$shader.gpu-after.txt"; then
        echo 'STOP GPU error counters changed; inspect snapshots'
        exit 1
    fi
    [ "$result" -le 1 ] || exit 1
done
