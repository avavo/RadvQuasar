#!/system/bin/sh
set -eu
cd "${1:?fresh regression directory required}"
[ -f vulkan.quasar.so ] && [ -f vkscenes ] || exit 2
[ ! -e regression ] || exit 2
mkdir -p regression/scenes
export MESA_SHADER_CACHE_DISABLE=true QUASAR_DIAG=${QUASAR_DIAG:-0}
BASE=/data/local/tmp/quasar-gta-0018-20261001
REF=/data/local/tmp/quasar-0019-20261001-01/regression/scenes-new
ICD="$PWD/vulkan.quasar.so"
run() {
    name=$1
    shift
    if ps -A -o COMM | grep -Eqi '^[[:space:]]*\[?(Cuphead|gta_sa)(\.exe)?\]?[[:space:]]*$'; then
        echo 'STOP game running'
        exit 2
    fi
    cat /sys/kernel/gpu/gpu_info > "regression/$name.gpu-before.txt"
    set +e
    timeout -s KILL 45 "$@" > "regression/$name.log" 2>&1
    result=$?
    set -e
    printf '%s exit=%s\n' "$name" "$result" | tee -a regression/exits.txt
    cat /sys/kernel/gpu/gpu_info > "regression/$name.gpu-after.txt"
    cmp -s "regression/$name.gpu-before.txt" "regression/$name.gpu-after.txt" || { echo 'STOP GPU error counters changed'; exit 1; }
    [ "$result" -eq 0 ] || [ "$result" -eq 3 ] || { cat "regression/$name.log"; exit 1; }
}
for i in 1 2 3; do
    run "triangle-$i" "$BASE/gfx/vktri" "$ICD" "$BASE/gfx/triangle.vert.spv" "$BASE/gfx/triangle.frag.spv"
done
run opaque "$BASE/opaque-probe" "$ICD"
run native-dma "$BASE/opaque-probe" "$ICD" native-dma
run ahb "$BASE/ahb-probe" --lib "$ICD" --only t1,t2,t3,t4 --w 64 --h 64 --frames 3
run image-memory ./vk-image-memory-probe "$ICD" . 4 256
for scene in $(./vkscenes list); do
    run "scenes/$scene" ./vkscenes "$ICD" "$BASE/l1/spv" regression/scenes "$scene"
done
same=0
diff=0
missing=0
for ref in "$REF"/*.bin; do
    name=${ref##*/}
    if [ ! -f "regression/scenes/$name" ]; then
        missing=$((missing + 1))
    elif cmp -s "$ref" "regression/scenes/$name"; then
        same=$((same + 1))
    else
        diff=$((diff + 1))
        echo "DIFF $name" >> regression/compare.txt
    fi
done
outputs=$(ls regression/scenes/*.bin | wc -l)
printf 'vertex_regression same=%s diff=%s missing=%s outputs=%s game_tested=0\n' "$same" "$diff" "$missing" "$outputs" | tee -a regression/compare.txt
[ "$same" -eq 220 ] && [ "$diff" -eq 0 ] && [ "$missing" -eq 0 ] && [ "$outputs" -eq 220 ]
