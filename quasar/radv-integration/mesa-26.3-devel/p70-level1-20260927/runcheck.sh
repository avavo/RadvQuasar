#!/system/bin/sh
# Runs every vk-scenes scene with RADV_XCLIPSE_RUNCHECK=1 and counts the
# register runs the MGFX remap scatters.
#   sh runcheck.sh <icd.so>
cd "$(dirname "$0")" || exit 1
mkdir -p l1/rc
for s in $(./l1/vkscenes list); do
    RADV_XCLIPSE_RUNCHECK=1 RADV_XCLIPSE_LOG=2 ./l1/vkscenes "$1" ./l1/spv l1/rc "$s" 2>&1 | grep SPLIT-RUN | sed "s/.*SPLIT-RUN/SPLIT-RUN/"
done | sort | uniq -c | sort -rn
