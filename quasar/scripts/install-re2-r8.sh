#!/system/bin/sh
set -eu
base=/data/user/0/com.winlator.vanilla
desktop=$base/files/imagefs/home/xuser-1/.wine/drive_c/users/xuser/Desktop
dest="$base/files/contents/adrenotools/reengine fix r8"
backup=$base/files/quasar-backups/re2-r8-20261011
if ps -A | grep -Eiq 're2.exe|Cuphead|GTAIV|GTA5|RDR2|wineserver'; then exit 2; fi
[ ! -e "$dest" ]
[ ! -e "$backup" ]
for name in 'Resident Evil 2 dx11.desktop' 'RESIDENT EVIL 2 dx12.desktop'; do
    grep -q 'version=reengine fix r7;' "$desktop/$name"
    grep -q 'DISABLE_BCN_COMPUTE=1' "$desktop/$name"
    grep -q 'WRAPPER_EMULATE_BCN=0' "$desktop/$name"
done
mkdir -p "$dest" "$backup"
cp /data/local/tmp/quasar-re2-r8-vulkan.so "$dest/vulkan.quasar.so"
cp /data/local/tmp/quasar-re2-r8-meta.json "$dest/meta.json"
chmod 644 "$dest/vulkan.quasar.so" "$dest/meta.json"
sha256sum "$dest/vulkan.quasar.so"
for name in 'Resident Evil 2 dx11.desktop' 'RESIDENT EVIL 2 dx12.desktop'; do
    target="$desktop/$name"
    cp "$target" "$backup/$name"
    awk '/^graphicsDriverConfig=/ {sub("version=reengine fix r7;", "version=reengine fix r8;")} {print}' "$target" > "$target.new"
    mv "$target.new" "$target"
    grep -q 'version=reengine fix r8;' "$target"
    grep '^envVars=' "$backup/$name" > "$backup/$name.env-before"
    grep '^envVars=' "$target" > "$backup/$name.env-after"
    cmp "$backup/$name.env-before" "$backup/$name.env-after"
    echo "shortcut_updated=$name environment_preserved=1"
done
echo 'driver_installed=r8 previous_driver_preserved=1 game_started=0 backup_persistent=1'
