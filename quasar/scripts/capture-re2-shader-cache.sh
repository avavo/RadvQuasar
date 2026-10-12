#!/system/bin/sh
set -eu
out=${1:?output directory required}
[ ! -e "$out" ]
mkdir -p "$out"
base=/data/user/0/com.winlator.vanilla/files
game='/storage/emulated/0/Games emuladores/pc/games pc/Resident-Evil-2DX12/RESIDENT EVIL 2  BIOHAZARD RE2'
date > "$out/time.txt"
ps -A -o PID,NAME,ARGS > "$out/processes.txt"
for name in vkd3d-proton.cache vkd3d-proton.cache.write; do
    if [ -f "$game/$name" ]; then
        sha256sum "$game/$name" >> "$out/source-before.sha256"
        cp "$game/$name" "$out/$name"
        sha256sum "$game/$name" >> "$out/source-after.sha256"
        sha256sum "$out/$name" >> "$out/copies.sha256"
    fi
done
for name in 'RESIDENT EVIL 2 dx12.desktop' 'Resident Evil 2 dx11.desktop'; do
    cp "$base/imagefs/home/xuser-1/.wine/drive_c/users/xuser/Desktop/$name" "$out/$name"
done
cp "$game/re2_config.ini" "$out/re2_config.ini"
echo "$out"
