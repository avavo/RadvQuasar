#!/system/bin/sh
# One GPU process at a time. Keep both exit codes and complete raw logs.
set -u
cd "$(dirname "$0")" || exit 1
ICD=${1:?ICD path required}
LABEL=${2:-baseline}
case "$LABEL" in *[!a-zA-Z0-9_-]*) echo 'invalid label'; exit 2;; esac
OUT=raw/$LABEL
if [ -e "$OUT" ]; then echo "refusing to overwrite $OUT"; exit 2; fi
mkdir -p "$OUT"
chmod 755 ./vk-dxvk-probe || exit 1
printf 'wave64=%s constant_mode=%s cache_disable=%s\n' "${QUASAR_PROBE_WAVE64:-0}" "${QUASAR_PROBE_CONSTANT_MODE:-0}" "${MESA_SHADER_CACHE_DISABLE:-0}" > "$OUT/options.txt"
for test in xfb xfb_resume robust_buffer null_buffer robust_texel null_texel robust_image null_image descriptor_array_dynamic; do
    for label in stock quasar; do
        driver=system
        [ "$label" = quasar ] && driver=$ICD
        timeout -s KILL 15 ./vk-dxvk-probe "$driver" . "$test" > "$OUT/$test-$label.log" 2>&1
        result=$?
        printf '%s %s exit=%s\n' "$test" "$label" "$result" | tee -a "$OUT/exits.txt"
    done
done
