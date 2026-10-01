#!/system/bin/sh
set -u
cd "$(dirname "$0")" || exit 1
ICD=${1:?ICD path required}
LABEL=${2:?Output label required}
case "$LABEL" in *[!a-zA-Z0-9_-]*) exit 2;; esac
OUT=raw/$LABEL
[ ! -e "$OUT" ] || exit 2
mkdir -p "$OUT" || exit 1
chmod 755 ./vk-descriptor-buffer-probe || exit 1
failed=0
for mode in sets buffer; do
  for shader in ssbo64 image1 image64 opaque; do
    [ "$shader" != opaque ] || [ "$mode" = buffer ] || continue
    for name in stock quasar; do
        driver=system
        [ "$name" != quasar ] || driver=$ICD
        option=$shader
        [ "$shader" != ssbo64 ] || option=
        timeout -s KILL 20 ./vk-descriptor-buffer-probe "$driver" . "$mode" $option > "$OUT/$mode-$shader-$name.log" 2>&1
        result=$?
        printf '%s %s %s exit=%s\n' "$mode" "$shader" "$name" "$result" | tee -a "$OUT/exits.txt"
        cat "$OUT/$mode-$shader-$name.log"
        [ "$result" -eq 0 ] || [ "$result" -eq 3 ] || failed=1
        if [ "$result" -eq 137 ] || [ "$result" -eq 124 ] || grep -q ' = -4 ' "$OUT/$mode-$shader-$name.log"; then
            printf 'Stopping GPU tests after timeout/device loss\n'
            exit 1
        fi
    done
  done
done
exit "$failed"
