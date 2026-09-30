#!/system/bin/sh
# Runs one scene N times under an environment assignment and prints the result hashes.
#   sh probe-env.sh <icd.so|system> <scene> <n> [VAR=value ...]
cd "$(dirname "$0")" || exit 1
D=$1; S=$2; N=$3; shift 3
mkdir -p l1/pe
i=0
while [ $i -lt "$N" ]; do
    h=$(env "$@" ./l1/vkscenes "$D" ./l1/spv l1/pe "$S" 2>/dev/null | grep RESULT | sed 's/.*tag=\([a-z0-9_]*\).*fnv=\(........\).*/\1:\2/' | tr '\n' ' ')
    echo "$* | $h"
    i=$((i + 1))
done