#!/system/bin/sh
set -eu
work=${1:?isolated app-owned test directory}
layer=${2:?isolated layer directory}
driver=${3:?stock or quasar}
label=${4:?fresh label}
cd "$work"
mkdir "$label"
for format in ${BCN_FORMATS:-bc1 bc2 bc3 bc4 bc5 bc7 bc1s bc2s bc3s bc4sn bc5sn bc6u bc6s bc7s}; do
    for variant in ${BCN_VARIANTS:-tight padded mip unaligned}; do
        sh ./run-layer-ab.sh "$work" "$layer" "$driver" "$label/$format-$variant" "$format" "$variant" || exit 1
        for api in legacy core khr; do
            log="$label/$format-$variant/$api/probe.log"
            grep -Fq "Loading layer library $layer/" "$log" || { echo 'FAIL wrong layer loaded'; exit 1; }
            grep -q '^bcn_queries=PASS' "$log" || { echo 'FAIL format query contract'; exit 1; }
            grep -Eq '^bcn_pattern=PASS|^bcn_state=PASS' "$log" || {
                # Native BC1-BC3 use a different interpolation oracle. This is NOT a PASS:
                # compare-bcn-hardening.py must require byte-identical stock/Quasar readbacks.
                case "$format" in bc1|bc2|bc3|bc1s|bc2s|bc3s|bc1rgb|bc1rgbs)
                    grep -q '^bcn_pattern=FAIL .*guard_violations=0' "$log" || exit 1;;
                    *) echo "FAIL $log"; exit 1;;
                esac
            }
        done
    done
done
echo "bcn_hardening_matrix=COMPLETE driver=$driver label=$label game_tested=0"
