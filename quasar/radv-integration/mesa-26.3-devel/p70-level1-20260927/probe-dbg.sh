#!/system/bin/sh
# Runs vk-scenes bisection probes (dbg<N>) with stock and one ICD.
#   sh probe-dbg.sh <icd.so> <run-id> <N>...
# Prints the centre pixel and the per-result hashes, stock first.
cd "$(dirname "$0")" || exit 1
ICD=$1
RUN=$2
shift 2
for n in "$@"; do
    for d in system "$ICD"; do
        o=./l1/dbg-$RUN/$n-$(basename "$d")
        mkdir -p "$o"
        ./l1/vkscenes "$d" ./l1/spv "$o" "dbg$n" > "$o/log" 2>&1
        h=$(grep RESULT "$o/log" | sed 's/.*tag=\([a-z_]*\).*fnv=\(........\).*/\1:\2/' | tr '\n' ' ')
        p=$(od -An -tx1 -j 8320 -N4 "$o/dbg${n}__color__64x64__RGBA8__4.bin" | tr -d ' \n')
        echo "dbg$n $(basename "$d") px(32,32)=$p $h"
    done
done
