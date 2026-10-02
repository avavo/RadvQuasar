#!/system/bin/sh
set -u
cd "${1:?fresh test directory required}" || exit 1
[ ! -e regression ] || exit 2
mkdir regression || exit 1
export MESA_SHADER_CACHE_DISABLE=true
run() {
    tag=$1
    shift
    if ps -A -o NAME | grep -Eqi 'Cuphead|gta_sa'; then exit 2; fi
    timeout -s KILL 45 "$@" > "regression/$tag.log" 2>&1
    result=$?
    printf '%s exit=%s\n' "$tag" "$result" | tee -a regression/exits.txt
    if [ "$result" -ne 0 ] && [ "$result" -ne 3 ]; then cat "regression/$tag.log"; exit 1; fi
}
BASE=/data/local/tmp/quasar-gta-0018-20261001
for driver in old new stock; do
    icd=$BASE/vulkan.quasar.so
    [ "$driver" != new ] || icd=./vulkan.quasar.so
    [ "$driver" != stock ] || icd=system
    for i in 1 2 3; do
        run "triangle-$driver-$i" "$BASE/gfx/vktri" "$icd" "$BASE/gfx/triangle.vert.spv" "$BASE/gfx/triangle.frag.spv"
    done
    if [ "$driver" = new ]; then
        run opaque "$BASE/opaque-probe" "$icd"
        run native-dma "$BASE/opaque-probe" "$icd" native-dma
        run ahb "$BASE/ahb-probe" --lib "$icd" --only t1,t2,t3,t4 --w 64 --h 64 --frames 3
    fi
    mkdir "regression/scenes-$driver" || exit 1
    for scene in $("$BASE/l1/vkscenes" list); do
        if ps -A -o NAME | grep -Eqi 'Cuphead|gta_sa'; then exit 2; fi
        timeout -s KILL 45 "$BASE/l1/vkscenes" "$icd" "$BASE/l1/spv" "regression/scenes-$driver" "$scene" > "regression/scenes-$driver/$scene.log" 2>&1
        result=$?
        printf '%s exit=%s\n' "$scene" "$result" >> "regression/scenes-$driver/exits.txt"
        if [ "$result" -ne 0 ] && [ "$result" -ne 3 ]; then cat "regression/scenes-$driver/$scene.log"; exit 1; fi
    done
    printf 'scenes-%s complete\n' "$driver"
done
printf 'regression_0019=COLLECTED\n'
