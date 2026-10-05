#!/system/bin/sh
# BC4/BC5/BC6H/BC7 (emulated by Quasar on the 940) and BC1-BC3 controls, one GPU process at a time,
# straight on the ICD (no launcher Wrapper or BCn layer). Stops on any GPU counter change.
#   sh run-bcn-emulated-device.sh <out-label> <icd.so|system> [variants]
cd "$(dirname "$0")" || exit 1
OUT=raw/${1:?label}; DRIVER=${2:?driver}; VARIANTS=${3:-"tight padded unaligned mip tiny imagecopy blockcopy state array volume swizzle float"}
case $DRIVER in system|/*) ;; *) DRIVER=$PWD/$DRIVER;; esac
[ ! -e "$OUT" ] || { echo 'REFUSED: output already exists' >&2; exit 2; }
APIS=${BCN_APIS:-"legacy core khr"}
FORMATS=${BCN_FORMATS:-"bc1 bc2 bc3 bc1s bc2s bc3s bc1rgb bc1rgbs bc4 bc4sn bc5 bc5sn bc7 bc7s bc6u bc6s"}
mkdir -p "$OUT"
if ps -A | grep -Eiq 'Cuphead|gta_sa|GTAIV|GTA5|RDR2|wineserver'; then
    echo 'REFUSED: close games before running GPU probes' >&2
    exit 2
fi
failed=0; tested=0
for api in $APIS; do
for f in $FORMATS; do
    for v in $VARIANTS; do
        if [ "$v" = float ]; then
            case $f in bc4sn|bc5sn|bc6u|bc6s) ;; *) continue;; esac
        fi
        key=$f-$v-$api
        cat /sys/kernel/gpu/gpu_info > "$OUT/$key.before.json"
        timeout -s KILL 30 ./vk-bcn-pattern-probe "$DRIVER" . "$f" "$v" "$api" > "$OUT/$key.log" 2>&1
        r=$?
        cat /sys/kernel/gpu/gpu_info > "$OUT/$key.after.json"
        cmp -s "$OUT/$key.before.json" "$OUT/$key.after.json" && g=same || g=CHANGED
        printf '%s %s api=%s exit=%s gpu=%s %s\n' "$f" "$v" "$api" "$r" "$g" "$(grep -E '^bcn_(pattern|state|bench)' "$OUT/$key.log" | tail -1)" |
            tee -a "$OUT/exits.txt"
        if [ "$g" != same ] || [ "$r" -ge 124 ]; then
            echo 'STOP: GPU counters changed or probe timed out' >&2
            exit 2
        fi
        tested=$((tested + 1))
        [ "$r" = 0 ] || failed=$((failed + 1))
    done
done
done
printf 'bcn_matrix tested=%s failed=%s game_tested=0\n' "$tested" "$failed" | tee -a "$OUT/exits.txt"
[ "$failed" = 0 ]
