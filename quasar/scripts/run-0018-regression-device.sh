#!/system/bin/sh
set -u
cd "${1:?fresh regression directory required}" || exit 1
[ ! -e regression-01 ] || exit 2
mkdir -p regression-01/triangle || exit 1
export MESA_SHADER_CACHE_DISABLE=true QUASAR_QUERY_PROBE=1
run() {
    tag=$1
    shift
    if ps -A -o NAME | grep -qi gta_sa; then
        printf 'STOP game running; no concurrent GPU probe\n'
        exit 2
    fi
    timeout -s KILL 60 "$@" > "regression-01/$tag.log" 2>&1
    result=$?
    printf '%s exit=%s\n' "$tag" "$result" | tee -a regression-01/exits.txt
    if [ "$result" -ne 0 ] && [ "$result" -ne 3 ]; then
        cat "regression-01/$tag.log"
        exit 1
    fi
}
for label in old new; do
    driver=./vulkan.quasar.so
    [ "$label" != old ] || driver=/data/local/tmp/quasar-p71f-0017-20261001/icd.so
    run "policy-$label" ./memory-audit "$driver"
    run "opaque-$label" ./opaque-probe "$driver"
    run "native-dma-$label" ./opaque-probe "$driver" native-dma
    run "ahb-$label" ./ahb-probe --lib "$driver" --only t1,t2,t3,t4 --w 64 --h 64 --frames 3
done
run package-hal ./ahb-probe --hal ./vulkan.quasar.so --only t1,t2,t3,t4 --w 64 --h 64 --frames 3
for i in 1 2 3 4 5 6 7 8 9 10; do
    for label in old new stock; do
        driver=./vulkan.quasar.so
        [ "$label" != old ] || driver=/data/local/tmp/quasar-p71f-0017-20261001/icd.so
        [ "$label" != stock ] || driver=system
        run "triangle/$i-$label" ./gfx/vktri "$driver" gfx/triangle.vert.spv gfx/triangle.frag.spv
    done
done
for label in old new stock; do
    driver=./vulkan.quasar.so
    [ "$label" != old ] || driver=/data/local/tmp/quasar-p71f-0017-20261001/icd.so
    [ "$label" != stock ] || driver=system
    mkdir "l1/$label" || exit 1
    for scene in $(./l1/vkscenes list); do
        if ps -A -o NAME | grep -qi gta_sa; then exit 2; fi
        timeout -s KILL 60 ./l1/vkscenes "$driver" ./l1/spv "./l1/$label" "$scene" > "l1/$label/$scene.log" 2>&1
        result=$?
        printf '%s exit=%s\n' "$scene" "$result" >> "l1/$label/exits.txt"
        if [ "$result" -ne 0 ] && [ "$result" -ne 3 ]; then
            cat "l1/$label/$scene.log"
            exit 1
        fi
    done
    printf 'scenes-%s complete\n' "$label"
done
printf 'regression_0018=COLLECTED\n'
