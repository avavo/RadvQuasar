#!/system/bin/sh
set -u
BASE=${1:?fresh test directory required}
if [ -e "$BASE/raw" ]; then echo "refusing to overwrite evidence"; exit 2; fi
mkdir -p "$BASE/raw/triangle" || exit 1
cd "$BASE" || exit 1
export MESA_SHADER_CACHE_DISABLE=true QUASAR_QUERY_PROBE=1
for label in old new p71e override; do
    driver=./icd.so
    [ "$label" = old ] && driver=/data/local/tmp/quasar-p71b/icd_p71b_0016.so
    [ "$label" = p71e ] && driver=/data/local/tmp/quasar-p71e-audit-20261001/vulkan.quasar.so
    if [ "$label" = override ]; then export RADV_XCLIPSE_IMPORT_HOST_VISIBLE=1; fi
    timeout -s KILL 30 ./memory-audit "$driver" > "raw/policy-$label.log" 2>&1
    printf 'policy-%s exit=%s\n' "$label" "$?" | tee -a raw/exits.txt
    timeout -s KILL 30 ./opaque-probe "$driver" > "raw/opaque-$label.log" 2>&1
    printf 'opaque-%s exit=%s\n' "$label" "$?" | tee -a raw/exits.txt
    unset RADV_XCLIPSE_IMPORT_HOST_VISIBLE
done
for label in old new; do
    driver=./icd.so
    [ "$label" = old ] && driver=/data/local/tmp/quasar-p71b/icd_p71b_0016.so
    timeout -s KILL 60 ./ahb-probe --lib "$driver" --only t1,t2,t3,t4 --w 64 --h 64 --frames 3 > "raw/ahb-$label.log" 2>&1
    printf 'ahb-%s exit=%s\n' "$label" "$?" | tee -a raw/exits.txt
done
for i in 1 2 3 4 5 6 7 8 9 10; do
    for label in old new; do
        driver=./icd.so
        [ "$label" = old ] && driver=/data/local/tmp/quasar-p71b/icd_p71b_0016.so
        timeout -s KILL 30 ./gfx/vktri "$driver" gfx/triangle.vert.spv gfx/triangle.frag.spv > "raw/triangle/$i-$label.log" 2>&1
        printf 'triangle-%s-%s exit=%s\n' "$i" "$label" "$?" | tee -a raw/exits.txt
    done
done
sh run-scenes.sh p71f-new ./icd.so > raw/scenes-exits.txt 2>&1
printf 'scenes_runner exit=%s\n' "$?" | tee -a raw/exits.txt
sha256sum icd.so memory-audit opaque-probe ahb-probe gfx/vktri l1/vkscenes > raw/device-hashes.txt
