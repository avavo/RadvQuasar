#!/system/bin/sh
set -eu
cd "${1:?test directory required}"
if [ -e raw/final ]; then echo 'refusing to overwrite evidence'; exit 2; fi
mkdir raw/final
for label in old new p71e override; do
    driver=./icd.so
    [ "$label" = old ] && driver=/data/local/tmp/quasar-p71b/icd_p71b_0016.so
    [ "$label" = p71e ] && driver=/data/local/tmp/quasar-p71e-audit-20261001/vulkan.quasar.so
    [ "$label" = override ] && export RADV_XCLIPSE_IMPORT_HOST_VISIBLE=1
    timeout -s KILL 30 ./memory-audit "$driver" > "raw/final/policy-$label.log" 2>&1
    timeout -s KILL 30 ./opaque-probe "$driver" > "raw/final/opaque-$label.log" 2>&1
    unset RADV_XCLIPSE_IMPORT_HOST_VISIBLE
done
for label in new p71e; do
    driver=./icd.so
    [ "$label" = p71e ] && driver=/data/local/tmp/quasar-p71e-audit-20261001/vulkan.quasar.so
    timeout -s KILL 30 ./opaque-probe "$driver" native-dma > "raw/final/native-dma-$label.log" 2>&1
done
timeout -s KILL 30 ./opaque-probe ./vulkan.quasar.so > raw/final/package-opaque.log 2>&1
timeout -s KILL 60 ./ahb-probe --hal ./vulkan.quasar.so --only t1,t2,t3,t4 --w 64 --h 64 --frames 3 > raw/final/package-hal.log 2>&1
original=$(getprop debug.radv_xclipse_import_host_visible)
trap 'setprop debug.radv_xclipse_import_host_visible "$original"' EXIT HUP INT TERM
setprop debug.radv_xclipse_import_host_visible 1
timeout -s KILL 30 ./memory-audit ./icd.so > raw/final/property-override.log 2>&1
RADV_XCLIPSE_IMPORT_HOST_VISIBLE=0 timeout -s KILL 30 ./memory-audit ./icd.so > raw/final/environment-precedence.log 2>&1
sha256sum icd.so memory-audit opaque-probe ahb-probe vulkan.quasar.so > raw/final/device-hashes.txt
printf 'p71f_final_runner=PASS\n'
