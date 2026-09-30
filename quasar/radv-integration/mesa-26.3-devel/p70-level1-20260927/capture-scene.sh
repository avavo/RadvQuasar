#!/system/bin/sh
# Captures the IBs (and BOs) one vk-scenes scene submits, with stock and one ICD.
#   sh capture-scene.sh <icd.so> <run-id> <scene>...
# Output: ./l1/cap-<run-id>/<scene>-<driver>/ib-NNNN.txt + BO dumps.
cd "$(dirname "$0")" || exit 1
ICD=$1
RUN=$2
shift 2
for s in "$@"; do
    for d in system "$ICD"; do
        o=$PWD/l1/cap-$RUN/$s-$(basename "$d")
        mkdir -p "$o"
        QUASAR_IB_CAPTURE_PREFIX=$o/ib QUASAR_IB_CAPTURE_BOS=1 \
            LD_PRELOAD=$PWD/libquasar_ib_capture.so \
            ./l1/vkscenes "$d" ./l1/spv "$o" "$s" > "$o/log" 2>&1
        echo "$s $(basename "$d") exit=$? ibs=$(ls "$o"/ib-*.txt 2>/dev/null | wc -l)"
    done
done
