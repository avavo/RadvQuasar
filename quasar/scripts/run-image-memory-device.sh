#!/system/bin/sh
set -u
cd "${1:?fresh device directory required}" || exit 1
[ ! -e raw ] || exit 2
mkdir raw || exit 1
chmod 755 vk-image-memory-probe || exit 1
export MESA_SHADER_CACHE_DISABLE=true
for resident in 0 256; do
    for driver in stock quasar diag1; do
        if ps -A -o NAME | grep -Eqi 'Cuphead|gta_sa'; then
            printf 'STOP game running; no concurrent GPU probe\n'
            exit 2
        fi
        icd=system
        [ "$driver" != quasar ] || icd=./production-0018.so
        [ "$driver" != diag1 ] || icd=./diag1.so
        timeout -s KILL 45 ./vk-image-memory-probe "$icd" . 4 "$resident" > "raw/$driver-$resident.log" 2>&1
        result=$?
        printf '%s resident_mib=%s exit=%s\n' "$driver" "$resident" "$result" | tee -a raw/exits.txt
        if [ "$result" -ne 0 ]; then
            cat "raw/$driver-$resident.log"
            printf 'STOP failed probe; no further GPU submit\n'
            exit 1
        fi
    done
done
printf 'image_memory_run=COLLECTED\n'
