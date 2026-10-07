#!/system/bin/sh
# Run a probe through the Winlator loader + Wrapper + adrenotools with a driver .so from this
# directory, as Winlator games load it (no BCn layer, empty implicit layers). Run under
# `run-as com.winlator.vanilla` from a directory inside the app's cache.
set -eu
driver=${1:?driver .so in this directory}; shift
prefix=/data/user/0/com.winlator.vanilla/files/imagefs/usr
hooks=$(dirname "$(pm path com.winlator.vanilla 2>/dev/null | head -1 | cut -d: -f2)")/lib/arm64
[ -d "$hooks" ] || { echo 'STOP: Winlator native library directory not found' >&2; exit 2; }
export LD_LIBRARY_PATH="$prefix/lib:$hooks" LD_PRELOAD=/system/lib64/libcrypto.so
export VK_ICD_FILENAMES="$prefix/share/vulkan/icd.d/wrapper_icd.aarch64.json"
export VK_IMPLICIT_LAYER_PATH="$PWD/empty-implicit" VK_LAYER_PATH="$PWD/empty-implicit"
export RADV_XCLIPSE_ADPF=0 TMPDIR="$PWD"
export ADRENOTOOLS_DRIVER_PATH="$PWD/" ADRENOTOOLS_DRIVER_NAME="$driver" ADRENOTOOLS_HOOKS_PATH="$hooks"
mkdir -p empty-implicit
exec "$@"
