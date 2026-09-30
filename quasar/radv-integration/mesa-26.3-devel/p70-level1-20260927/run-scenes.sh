#!/system/bin/sh
# Runs the Level 1 scenes (quasar/tools/vk-scenes.c) with one driver.
#   sh run-scenes.sh <label> <icd.so|system> [scene...]
# Results land in ./l1/<label>/; one process per scene, 60 s timeout each.
cd "$(dirname "$0")" || exit 1
LABEL=$1
DRV=$2
shift 2
OUT=./l1/$LABEL
mkdir -p "$OUT"
SCENES="$*"
[ -z "$SCENES" ] && SCENES=$(./l1/vkscenes list)
for s in $SCENES; do
    timeout 60 ./l1/vkscenes "$DRV" ./l1/spv "$OUT" "$s" > "$OUT/$s.log" 2>&1
    echo "$s exit=$?" | tee -a "$OUT/exits.txt"
done
