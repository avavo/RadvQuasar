#!/bin/bash
# BCn controls for the Miles Morales memory build: defaults, BC5 ASTC (2D/3D), BC7->BC3 storage alias and RGB9E5.
# Usage: run-spiderman-alias-controls.sh <adb-serial> <remote-dir-with-probe-and-candidate.so> <output-dir>
set -u
export MSYS_NO_PATHCONV=1
ADB="C:/Users/usuario/Downloads/platform-tools/adb.exe -s $1"; R=$2; D=$3
mkdir -p "$D"
$ADB shell "sha256sum $R/candidate.so; cat /sys/kernel/gpu/gpu_info; dumpsys battery | grep temperature | head -1" > "$D/before.txt"
run() {
   local name=$1 fmt=$2 scene=$3; shift 3
   $ADB shell "cd $R; timeout -s KILL 45 env MESA_SHADER_CACHE_DISABLE=true RADV_XCLIPSE_ADPF=0 QUASAR_LOG=0 QUASAR_DIAG=0 $* ./vk-bcn-pattern-probe $R/candidate.so $R $fmt $scene core; echo exit=\$?" > "$D/$name.log" 2>&1
   echo "$name $(grep -o 'exit=[0-9]*' "$D/$name.log")"
}
for s in tight padded unaligned tiny mip array volume imagecopy blockcopy state linear multiregion mipbatch swizzle; do run default-bc5-$s bc5 $s; done
for s in tight mip volume array; do run default-bc5sn-$s bc5sn $s; done
for f in bc6u bc6s; do for s in float mip volume array unaligned tiny imagecopy padded; do run default-$f-$s $f $s; done; done
for s in tight mip volume array linear; do run default-bc4-$s bc4 $s; done
for s in tight mip volume; do run default-bc4sn-$s bc4sn $s; done
for f in bc7 bc7s; do for s in tight padded unaligned tiny mip array volume imagecopy blockcopy linear state; do run default-$f-$s $f $s; done; done
for f in bc7 bc7s; do for s in tight padded unaligned tiny mip array volume imagecopy blockcopy multiregion mipbatch linear state; do
   run alias-$f-$s $f $s QUASAR_BCN_COMPRESSED=2 RADV_XCLIPSE_BC7_ALIAS=1; done; done
for s in float mip volume; do run rgb9e5-bc6u-$s bc6u $s QUASAR_BC6H_RGB9E5=1; done
run astc3d-off-bc5-volume bc5 volume QUASAR_BC5_ASTC_3D=0
run mode2-bc5-volume bc5 volume QUASAR_BCN_COMPRESSED=2
run mode2-eac-bc5-tight bc5 tight QUASAR_BCN_COMPRESSED=2 QUASAR_BC5_ASTC=0
$ADB shell "cat /sys/kernel/gpu/gpu_info; dumpsys battery | grep temperature | head -1" > "$D/after.txt"
echo DONE
