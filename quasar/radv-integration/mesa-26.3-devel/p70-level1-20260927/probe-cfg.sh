#!/system/bin/sh
# Runs one scene once per configuration, keeping each result in l1/cfg-<run>/<tag>/.
#   sh probe-cfg.sh <icd.so> <run> <scene> <tag>=<VAR=v,VAR=v> ...   (tag "stock" runs the vendor ICD)
cd "$(dirname "$0")" || exit 1
ICD=$1; RUN=$2; S=$3; shift 3
for c in "$@"; do
    tag=${c%%=*}; envs=${c#*=}
    o=./l1/cfg-$RUN/$tag; mkdir -p "$o"
    d=$ICD; [ "$tag" = stock ] && d=system
    env $(echo "$envs" | tr ',' ' ') ./l1/vkscenes "$d" ./l1/spv "$o" "$S" > "$o/$S.log" 2>&1
    echo "$tag $(grep RESULT "$o/$S.log" | sed 's/.*fnv=//' | tr '\n' ' ')"
done