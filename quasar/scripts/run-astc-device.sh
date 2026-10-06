#!/system/bin/sh
set -u
cd "$(dirname "$0")" || exit 2
LABEL=${1:?label}; DRIVER=${2:?driver}; CORPUS=${3:?corpus-directory}
case $LABEL in ''|*[!a-zA-Z0-9_-]*) echo 'REFUSED: invalid output label' >&2; exit 2;; esac
case $DRIVER in system|/*) ;; *) DRIVER=$PWD/$DRIVER;; esac
OUT=raw/$LABEL
[ ! -e "$OUT" ] || { echo 'REFUSED: output exists' >&2; exit 2; }
if ps -A | grep -Eiq 'Cuphead|gta_sa|GTAIV|GTA5|RDR2|wineserver'; then
    echo 'REFUSED: close games before GPU probes' >&2; exit 2
fi
mkdir -p "$OUT" || exit 2
for NAME in rgb rgba bc4 bc5; do
    cat /sys/kernel/gpu/gpu_info > "$OUT/$NAME.before.json" || exit 2
    [ -s "$OUT/$NAME.before.json" ] || exit 2
    RADV_XCLIPSE_NATIVE_ASTC=1 RADV_XCLIPSE_BC_TRANSCODE_ASTC=0 timeout -s KILL 25 ./vk-astc-probe "$DRIVER" . "$CORPUS/$NAME.astc" "$CORPUS/$NAME.decoded.rgba" > "$OUT/$NAME.log" 2>&1
    RESULT=$?
    cat /sys/kernel/gpu/gpu_info > "$OUT/$NAME.after.json" || exit 2
    if [ "$RESULT" != 0 ] || ! cmp -s "$OUT/$NAME.before.json" "$OUT/$NAME.after.json"; then
        echo "STOP: case=$NAME exit=$RESULT; failure, timeout or changed GPU counters" >&2; exit 1
    fi
    grep '^astc_probe=PASS' "$OUT/$NAME.log" || exit 1
done
echo 'astc_native_matrix=PASS cases=4 game_tested=0'
