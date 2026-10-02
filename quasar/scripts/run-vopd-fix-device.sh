#!/system/bin/sh
set -eu
cd "${1:?fresh test directory required}"
OUT=p72-compute
[ ! -e "$OUT" ] || exit 2
mkdir "$OUT"
export MESA_SHADER_CACHE_DISABLE=true
export QUASAR_DIAG=0
ICD="$PWD/vulkan.quasar.so"
for mode in default wave64; do
    if [ "$mode" = wave64 ]; then export QUASAR_PROBE_WAVE64=1; else unset QUASAR_PROBE_WAVE64; fi
    for test in robust_buffer null_buffer robust_texel null_texel robust_image null_image descriptor_array_dynamic; do
        if ps -A -o COMM | grep -Eqi '^[[:space:]]*\[?(Cuphead|gta_sa)(\.exe)?\]?[[:space:]]*$'; then
            echo 'STOP game running'
            exit 2
        fi
        cat /sys/kernel/gpu/gpu_info > "$OUT/$mode-$test.gpu-before.txt"
        set +e
        timeout -s KILL 15 ./vk-dxvk-probe "$ICD" . "$test" > "$OUT/$mode-$test.log" 2>&1
        result=$?
        set -e
        printf '%s %s exit=%s\n' "$mode" "$test" "$result" | tee -a "$OUT/exits.txt"
        grep -E '^RESULT |^IMAGE_STORE |^dxvk_probe |^FAIL ' "$OUT/$mode-$test.log" || true
        cat /sys/kernel/gpu/gpu_info > "$OUT/$mode-$test.gpu-after.txt"
        if ! cmp -s "$OUT/$mode-$test.gpu-before.txt" "$OUT/$mode-$test.gpu-after.txt"; then
            echo 'STOP GPU error counters changed'
            exit 1
        fi
        [ "$result" -le 1 ] || exit 1
    done
done
