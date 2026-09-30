#!/system/bin/sh
# Quad-count sweep of the dbg probe: prints the colour hash per driver.
#   sh sweep-quads.sh <icd.so> <dbgN> <n>...
cd "$(dirname "$0")" || exit 1
ICD=$1; P=$2; shift 2
mkdir -p l1/sweep
for n in "$@"; do
    s=$(QUASAR_DBG_QUADS=$n ./l1/vkscenes system ./l1/spv l1/sweep "$P" | grep 'tag=color' | sed 's/.*fnv=\(........\).*/\1/')
    q=$(QUASAR_DBG_QUADS=$n ./l1/vkscenes "$ICD" ./l1/spv l1/sweep "$P" 2>/dev/null | grep 'tag=color' | sed 's/.*fnv=\(........\).*/\1/')
    [ "$s" = "$q" ] && v=SAME || v=DIFF
    echo "$P quads=$n stock=$s quasar=$q $v"
done